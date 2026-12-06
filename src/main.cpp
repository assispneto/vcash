#include <Arduino.h>
#include <Preferences.h>           // memoria nao volatil (NVS)
#include "esp_sleep.h"             // deep sleep
#include "driver/rtc_io.h"         // pull-up do pino de despertar

// FreeRTOS
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#include "pinout.h"       // mapa de pinos
#include "app_config.h"   // tempos e limites

#include "core_estatistica.h"     // mediana
#include "core_classificador.h"   // HSV e base de calibracao
#include "hal_cor.h"              // sensores de cor e LEDs
#include "hal_audio.h"            // DFPlayer e buzzer
#include "mensagens.h"            // catalogo de audios do cartao SD

typedef struct {
  uint16_t r;
  uint16_t g;
  uint16_t b;
  uint16_t c;
  bool saturado;   // algum sensor saturou em alguma amostra
} DadosSensor_t;

SemaphoreHandle_t xMutexSerial;
SemaphoreHandle_t xMutexPerifericos;
QueueHandle_t xFilaCores;
QueueHandle_t xFilaParaHSB;

TaskHandle_t xTaskLeituraHandle       = NULL;
TaskHandle_t xTaskProcessamentoHandle = NULL;
TaskHandle_t xTaskCalcRGBtoHSBHandle  = NULL;
TaskHandle_t xTaskBotaoHandle         = NULL;
TaskHandle_t xTaskDiagnosticoHandle   = NULL;
TaskHandle_t xTaskEnergiaHandle       = NULL;

volatile uint32_t ultimaAtividadeMs = 0;   // ultimo uso (botao ou audio)
volatile uint32_t tempoBotaoMs      = 0;   // instante do botao, para medir resposta

// Guardado na RTC: sobrevive ao deep sleep
RTC_DATA_ATTR bool dormiuPorBateria = false;

Preferences prefs;

void tocarMensagem(Mensagem mensagem);

void vTaskLeitura(void *pvParameters);
void vTaskProcessamento(void *pvParameters);
void vTaskCalcRGBtoHSB(void *pvParameters);
void vTaskBotao(void *pvParameters);
void vTaskDiagnostico(void *pvParameters);
void vTaskEnergia(void *pvParameters);

// ----------------- FUNCOES AUXILIARES -----------------
static void logSerial(const char *msg) {
  if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
    Serial.println(msg);
    xSemaphoreGive(xMutexSerial);
  }
}

static void imprimirAguardando() {
  logSerial("-> Pressione o botao para uma nova leitura.");
  logSerial("=========================================");
}

static void logStack(const char *nome) {
#if DEBUG_STACK
  if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
    Serial.printf("[stack] %s livre minimo: %u bytes\n", nome, (unsigned)uxTaskGetStackHighWaterMark(NULL));
    xSemaphoreGive(xMutexSerial);
  }
#endif
}

static void registrarAtividade() {
  ultimaAtividadeMs = millis();
}

static void criarTask(TaskFunction_t f, const char *nome, uint32_t stackBytes,
                      UBaseType_t prio, TaskHandle_t *handle, BaseType_t core) {
  if (xTaskCreatePinnedToCore(f, nome, stackBytes, NULL, prio, handle, core) != pdPASS) {
    Serial.printf("Erro ao criar a task %s\n", nome);
    for (;;) delay(1000);
  }
}

// Fallback quando o DFPlayer falha (FOp01)
// Notas: 1 a 7 bipes curtos (2, 5, 10, 20, 50, 100, 200)
// Nao identificada: 1 longo | Sem nota: 2 longos | Bateria: 3 longos
static void bipesFallback(Mensagem mensagem) {
  switch (mensagem) {
    case Mensagem::R2:                  buzzer::sequencia(1, 0); break;
    case Mensagem::R5:                  buzzer::sequencia(2, 0); break;
    case Mensagem::R10:                 buzzer::sequencia(3, 0); break;
    case Mensagem::R20:                 buzzer::sequencia(4, 0); break;
    case Mensagem::R50:                 buzzer::sequencia(5, 0); break;
    case Mensagem::R100:                buzzer::sequencia(6, 0); break;
    case Mensagem::R200:                buzzer::sequencia(7, 0); break;
    case Mensagem::NaoIdentificada:     buzzer::sequencia(0, 1); break;
    case Mensagem::SemNota:             buzzer::sequencia(0, 2); break;
    case Mensagem::BateriaFraca:
    case Mensagem::BateriaDescarregada: buzzer::sequencia(0, 3); break;
    default: break;   // boas-vindas nao tem bipe
  }
}

// Le a bateria em mV (media de 16 leituras)
static uint32_t lerBateriaMv() {
  uint32_t soma = 0;
  for (uint8_t i = 0; i < 16; i++) {
    soma += analogReadMilliVolts(BAT_PIN);
    vTaskDelay(pdMS_TO_TICKS(2));
  }
  return (uint32_t)((soma / 16) * FATOR_DIVISOR);
}

// Desliga perifericos e entra em deep sleep.
// Acorda quando o botao for pressionado (nivel baixo no GPIO33).
static void entrarDeepSleep(bool porBateria) {
  // garante que nenhuma leitura ou audio esta em andamento
  xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);

  cor::desligar();
  audio::dormir();      // DFPlayer em modo de baixo consumo
  buzzer::desligar();

  dormiuPorBateria = porBateria;

  if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(200)) == pdTRUE) {
    Serial.println(porBateria ? "Bateria critica: entrando em deep sleep."
                              : "Inatividade: entrando em deep sleep.");
    Serial.flush();
  }

  rtc_gpio_pullup_en((gpio_num_t)BOTAO_PIN);
  rtc_gpio_pulldown_dis((gpio_num_t)BOTAO_PIN);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOTAO_PIN, 0);
  esp_deep_sleep_start();
}

// ----------------- SETUP -----------------
void setup() {
  Serial.begin(115200);

  esp_sleep_wakeup_cause_t causa = esp_sleep_get_wakeup_cause();
  bool acordouPeloBotao = (causa == ESP_SLEEP_WAKEUP_EXT0);
  if (acordouPeloBotao) {
    rtc_gpio_deinit((gpio_num_t)BOTAO_PIN);   // devolve o pino ao modo digital
    Serial.println(dormiuPorBateria ? "Acordou pelo botao (estava sem bateria)."
                                    : "Acordou pelo botao.");
  }

  // Mostra o historico salvo na memoria nao volatil
  prefs.begin("vcash", true);
  Serial.printf("Desligamentos por bateria critica: %u (ultima tensao: %u mV)\n",
                prefs.getUInt("desl_crit", 0), prefs.getUInt("ultima_mv", 0));
  prefs.end();

  pinMode(BOTAO_PIN, INPUT_PULLUP);

  analogSetPinAttenuation(BAT_PIN, ADC_11db);   // faixa ate ~3,1 V no pino

  // Sensores de cor e LEDs: pinos e ajustes vem de pinout.h e app_config.h
  cor::Config cfgCor;
  cfgCor.sda1 = SDA_PIN;   cfgCor.scl1 = SCL_PIN;
  cfgCor.sda2 = SDA2_PIN;  cfgCor.scl2 = SCL2_PIN;
  cfgCor.led1 = LED_PIN;   cfgCor.led2 = LED2_PIN;
  cfgCor.dutyLed1 = LED_DUTY;
  cfgCor.dutyLed2 = LED2_DUTY;
  cfgCor.modo = MODO_SENSORES;
  cfgCor.nAmostras = N_AMOSTRAS;
  cfgCor.estabilizacaoMs = ESTABILIZACAO_LED_MS;
  cfgCor.esperaExtraMs = ESPERA_EXTRA_AMOSTRA_MS;
  cor::iniciar(cfgCor);

  // Saida sonora
  audio::Config cfgAudio;
  cfgAudio.pinoRx = DFPLAYER_RX_PIN;
  cfgAudio.pinoTx = DFPLAYER_TX_PIN;
  cfgAudio.volume = DFPLAYER_VOLUME;
  cfgAudio.timeoutMs = DFPLAYER_TIMEOUT_MS;
  audio::iniciar(cfgAudio);
  buzzer::iniciar(BUZZER_PIN);

  xFilaCores        = xQueueCreate(5, sizeof(DadosSensor_t));
  xFilaParaHSB      = xQueueCreate(5, sizeof(DadosSensor_t));
  xMutexSerial      = xSemaphoreCreateMutex();
  xMutexPerifericos = xSemaphoreCreateMutex();

  if (xFilaCores == NULL || xFilaParaHSB == NULL ||
      xMutexSerial == NULL || xMutexPerifericos == NULL) {
    Serial.println("Erro ao criar recursos do FreeRTOS");
    for (;;) delay(1000);
  }

  registrarAtividade();

  // Ao ligar normalmente toca boas-vindas. Ao acordar pelo botao, ja faz a leitura.
  if (!acordouPeloBotao) {
    tocarMensagem(Mensagem::BoasVindas); 
  }
  
  // Core 1: leitura e processamento | Core 0: energia e diagnostico
  //         funcao             nome               stack prio handle                   core
  criarTask(vTaskBotao,         "TaskBotao",       2048, 3, &xTaskBotaoHandle,         1);
  criarTask(vTaskLeitura,       "TaskLeitura",     4096, 2, &xTaskLeituraHandle,       1);
  criarTask(vTaskProcessamento, "TaskProcessa",    4096, 2, &xTaskProcessamentoHandle, 1);
  criarTask(vTaskCalcRGBtoHSB,  "TaskCalcHSB",     4096, 2, &xTaskCalcRGBtoHSBHandle,  1);
  criarTask(vTaskEnergia,       "TaskEnergia",     4096, 1, &xTaskEnergiaHandle,       0);
  criarTask(vTaskDiagnostico,   "TaskDiagnostico", 4096, 1, &xTaskDiagnosticoHandle,   0);

  if (acordouPeloBotao) {
    tempoBotaoMs = millis();
    xTaskNotifyGive(xTaskLeituraHandle);
  }

  Serial.println("Pressione o botao para fazer UMA leitura...");
}

void loop() {
  vTaskDelete(NULL);
}

// ----------------- TASK BOTAO -----------------
// Varre o botao a cada 10 ms com debounce e avisa a leitura
void vTaskBotao(void *pvParameters) {
  bool estadoEstavel = digitalRead(BOTAO_PIN);   // ignora botao ja pressionado no inicio
  uint8_t contador = 0;
  TickType_t ultimoWake = xTaskGetTickCount();

  for (;;) {
    bool leitura = digitalRead(BOTAO_PIN);

    if (leitura == estadoEstavel) {
      contador = 0;
    } else if (++contador >= DEBOUNCE_AMOSTRAS) {
      estadoEstavel = leitura;
      contador = 0;
      if (estadoEstavel == LOW && xTaskLeituraHandle != NULL) {
        tempoBotaoMs = millis();
        registrarAtividade();
        xTaskNotifyGive(xTaskLeituraHandle);
      }
    }
    vTaskDelayUntil(&ultimoWake, pdMS_TO_TICKS(PERIODO_BOTAO_MS));
  }
}

// ----------------- TASK LEITURA -----------------
void vTaskLeitura(void *pvParameters) {
  cor::Amostras amostras;

  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (!cor::disponivel()) {
      imprimirAguardando();
      continue;
    }

    logSerial("=========================================");
    logSerial("LEITURA INICIADA: mantenha a nota parada no sensor...");

    // aquisicao com acesso exclusivo aos perifericos
    xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);
    cor::adquirir(amostras);
    xSemaphoreGive(xMutexPerifericos);

    // mediana de cada canal descarta amostras com ruido
    DadosSensor_t med;
    med.r = mediana(amostras.r, amostras.n);
    med.g = mediana(amostras.g, amostras.n);
    med.b = mediana(amostras.b, amostras.n);
    med.c = mediana(amostras.c, amostras.n);
    med.saturado = amostras.saturado;

    ulTaskNotifyTake(pdTRUE, 0);   // descarta apertos feitos durante a leitura

    if (xQueueSend(xFilaCores, &med, pdMS_TO_TICKS(100)) != pdTRUE) {
      logSerial("Erro: fila de cores cheia, leitura descartada.");
      imprimirAguardando();
    }
    logStack("Leitura");
  }
}

// ----------------- TASK PROCESSAMENTO -----------------
// Valida a leitura: sem nota ou saturada
void vTaskProcessamento(void *pvParameters) {
  DadosSensor_t d;

  for (;;) {
    if (xQueueReceive(xFilaCores, &d, portMAX_DELAY) == pdTRUE) {

      bool semNota = (d.c < LIMITE_PROXIMIDADE);

      if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
        Serial.print("R: "); Serial.print(d.r);
        Serial.print(" | G: "); Serial.print(d.g);
        Serial.print(" | B: "); Serial.print(d.b);
        Serial.print(" | C: "); Serial.print(d.c);

        if (semNota)         Serial.println(" || Leitura: Distante / Sem nota");
        else if (d.saturado) Serial.println(" || Leitura SATURADA: reduza ganho/integracao/LED");
        else                 Serial.println(" || Calculando...");
        xSemaphoreGive(xMutexSerial);
      }

      if (semNota) {
        tocarMensagem(Mensagem::SemNota);
        imprimirAguardando();
      } else if (d.saturado) {
        tocarMensagem(Mensagem::NaoIdentificada);
        imprimirAguardando();
      } else if (xQueueSend(xFilaParaHSB, &d, pdMS_TO_TICKS(100)) != pdTRUE) {
        logSerial("Erro: fila HSB cheia, leitura descartada.");
        imprimirAguardando();
      }
      logStack("Processamento");
    }
  }
}

// ----------------- TASK RGB -> HSB -----------------
// Converte para HSV e classifica a nota
void vTaskCalcRGBtoHSB(void *pvParameters) {
  DadosSensor_t dados;

  for (;;) {
    if (xQueueReceive(xFilaParaHSB, &dados, portMAX_DELAY) == pdTRUE) {

      CorHsv cor = rgbParaHsv(dados.r, dados.g, dados.b, dados.c);
      Cedula cedula = classificar(cor, dados.c);
        if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
        Serial.print("H: "); Serial.print(cor.h, 1);
        Serial.print(" | S: "); Serial.print(cor.s, 2);
        Serial.print(" | V: "); Serial.print(cor.v, 2);
        Serial.print(" || Resultado: "); Serial.println(nomeCedula(cedula));
        xSemaphoreGive(xMutexSerial);
      }

      tocarMensagem(mensagemDaCedula(cedula));
      imprimirAguardando();
      logStack("CalcHSB");
    }
  }
}

// ----------------- TASK DIAGNOSTICO -----------------
// Verifica sensores e DFPlayer a cada 30 s e alerta em caso de falha
void vTaskDiagnostico(void *pvParameters) {
  TickType_t ultimoWake = xTaskGetTickCount();

  for (;;) {
    xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);

    bool estadoSensor1 = !cor::emUso(1) || cor::responde(1);
    bool estadoSensor2 = !cor::emUso(2) || cor::responde(2);
    bool estadoAudio   = audio::verificar();   // tambem ativa ou desativa o fallback

    xSemaphoreGive(xMutexPerifericos);

    if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
      Serial.println("=========================");
      Serial.println("DIAGNOSTICO DO VCASH");
      if (cor::emUso(1)) {
        Serial.print("Sensor 1: ");
        Serial.println(estadoSensor1 ? "OK" : "FALHA");
      }
      if (cor::emUso(2)) {
        Serial.print("Sensor 2: ");
        Serial.println(estadoSensor2 ? "OK" : "FALHA");
      }
      Serial.print("DFPlayer: ");
      Serial.println(estadoAudio ? "OK" : "FALHA (usando buzzer)");
      Serial.println("=========================");
      xSemaphoreGive(xMutexSerial);
    }

    if (!estadoSensor1 || !estadoSensor2 || !estadoAudio) {
      buzzer::alerta();
    }

    vTaskDelayUntil(&ultimoWake, pdMS_TO_TICKS(PERIODO_DIAGNOSTICO_MS));
  }
}

// ----------------- TASK ENERGIA -----------------
// Monitora a bateria e a inatividade. Entra em deep sleep quando:
//  - a bateria fica abaixo do limite critico (FOp02), ou
//  - o sistema fica sem uso por INATIVIDADE_MS
void vTaskEnergia(void *pvParameters) {
  TickType_t ultimoWake = xTaskGetTickCount();
  uint32_t segundos = PERIODO_BATERIA_S;   // forca leitura logo no inicio
  uint32_t ultimoAvisoS = 0;
  bool avisouFraca = false;
  bool divisorAusente = false;

  for (;;) {
    // ---- Bateria ----
    if (segundos >= PERIODO_BATERIA_S) {
      segundos = 0;
      uint32_t mv = lerBateriaMv();

      if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
        Serial.printf("Bateria: %u mV\n", mv);
        xSemaphoreGive(xMutexSerial);
      }

      if (mv < BAT_AUSENTE_MV) {
        // leitura impossivel para a celula: divisor desligado ou alimentado por USB
        if (!divisorAusente) logSerial("Aviso: leitura de bateria invalida, monitoramento ignorado.");
        divisorAusente = true;
      } else if (mv < BAT_CRITICA_MV) {
        // confirma depois de 2 s para evitar queda momentanea durante o audio
        vTaskDelay(pdMS_TO_TICKS(2000));
        mv = lerBateriaMv();
        if (mv < BAT_CRITICA_MV && mv >= BAT_AUSENTE_MV) {
          tocarMensagem(Mensagem::BateriaDescarregada);
          vTaskDelay(pdMS_TO_TICKS(3000));   // espera o audio terminar

          // salva o estado na memoria nao volatil
          prefs.begin("vcash", false);
          prefs.putUInt("desl_crit", prefs.getUInt("desl_crit", 0) + 1);
          prefs.putUInt("ultima_mv", mv);
          prefs.end();

          entrarDeepSleep(true);
        }
      } else if (mv < BAT_FRACA_MV) {
        uint32_t agoraS = millis() / 1000;
        if (!avisouFraca || (agoraS - ultimoAvisoS) >= REPETE_AVISO_S) {
          tocarMensagem(Mensagem::BateriaFraca);
          avisouFraca = true;
          ultimoAvisoS = agoraS;
        }
      } else {
        avisouFraca = false;
        divisorAusente = false;
      }
    }

    // ---- Inatividade ----
    if ((millis() - ultimaAtividadeMs) >= INATIVIDADE_MS) {
      entrarDeepSleep(false);
    }

    segundos += PERIODO_ENERGIA_MS / 1000;
    vTaskDelayUntil(&ultimoWake, pdMS_TO_TICKS(PERIODO_ENERGIA_MS));
  }
}

// ----------------- AUDIO -----------------
// Toca uma mensagem. Se o DFPlayer falhar, usa o buzzer.
void tocarMensagem(Mensagem mensagem) {
  xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);
  if (audio::operante()) audio::tocar(static_cast<uint8_t>(mensagem));
  else                   bipesFallback(mensagem);
  xSemaphoreGive(xMutexPerifericos);

  // mede o tempo entre o botao e o comando de audio (RNF03)
  bool avisoDeBateria = (mensagem == Mensagem::BateriaFraca ||
                         mensagem == Mensagem::BateriaDescarregada);
  if (tempoBotaoMs != 0 && !avisoDeBateria) {
    uint32_t dt = millis() - tempoBotaoMs;
    tempoBotaoMs = 0;
    if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
      Serial.printf("Tempo botao -> comando de audio: %u ms\n", (unsigned)dt);
      xSemaphoreGive(xMutexSerial);
    }
  }

  registrarAtividade();
}