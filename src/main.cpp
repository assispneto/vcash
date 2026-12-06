#include <Arduino.h>
#include <Wire.h>                  // comunicacao I2C
#include <Preferences.h>           // memoria nao volatil (NVS)
#include "Adafruit_TCS34725.h"     // sensor de cor
#include "DFRobotDFPlayerMini.h"   // modulo de audio
#include "esp_sleep.h"             // deep sleep
#include "driver/rtc_io.h"         // pull-up do pino de despertar

// FreeRTOS
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// ----------------- PINOS -----------------
// Sensor 1 -> barramento I2C 0 (Wire)
#define SDA_PIN   21
#define SCL_PIN   22

// Sensor 2 -> barramento I2C 1 (Wire1)
#define SDA2_PIN  25
#define SCL2_PIN  26

#define LED_PIN    4    // led externo do sensor 1
#define LED2_PIN   27   // led externo do sensor 2
#define BOTAO_PIN  33   // botao (precisa ser pino RTC para acordar do deep sleep)
#define BUZZER_PIN 13   // buzzer de alerta e fallback
#define BAT_PIN    34   // leitura da bateria pelo divisor de tensao

// DFPlayer na Serial2
#define DFPLAYER_RX_PIN 16
#define DFPLAYER_TX_PIN 17

// ----------------- SELECAO DE SENSORES -----------------
// 0 = so sensor 1, 1 = so sensor 2, 2 = os dois com media
#define MODO_SENSORES 2

// ----------------- PARAMETROS DE LEITURA -----------------
#define LIMITE_PROXIMIDADE 150                       // canal C abaixo disso = sem nota
#define CONTAGEM_MAXIMA    (1024UL * (256 - 0xEB))   // saturacao com integracao de 50 ms

#define N_AMOSTRAS               7     // amostras por leitura
#define ESPERA_EXTRA_AMOSTRA_MS  0     // pausa extra entre amostras
#define PERIODO_BOTAO_MS         10    // periodo de varredura do botao
#define DEBOUNCE_AMOSTRAS        3     // amostras iguais para validar o botao
#define LED_DUTY                 80    // brilho do led 1 (0-255)
#define LED2_DUTY                80    // brilho do led 2 (0-255)
#define ESTABILIZACAO_LED_MS     10    // espera da luz antes de ler

// ----------------- PARAMETROS DE ENERGIA -----------------
#define FATOR_DIVISOR        2.0f     // divisor 100k + 100k
#define BAT_FRACA_MV         3500     // aviso de bateria fraca
#define BAT_CRITICA_MV       3300     // desliga em deep sleep
#define BAT_AUSENTE_MV       2500     // abaixo disso o divisor nao esta ligado
#define PERIODO_ENERGIA_MS   1000     // ciclo da task de energia
#define PERIODO_BATERIA_S    60       // le a bateria a cada 60 s
#define REPETE_AVISO_S       300      // repete aviso de bateria fraca a cada 5 min
#define INATIVIDADE_MS       60000    // sem uso por 60 s = deep sleep

// ----------------- DIAGNOSTICO -----------------
#define PERIODO_DIAGNOSTICO_MS 30000  // verifica perifericos a cada 30 s

// ----------------- AUDIOS NO CARTAO SD (/mp3) -----------------
#define AUDIO_2_REAIS       1   // "essa eh uma nota de 2 reais"
#define AUDIO_5_REAIS       2   // "essa eh uma nota de 5 reais"
#define AUDIO_10_REAIS      3   // "essa eh uma nota de 10 reais"
#define AUDIO_20_REAIS      4   // "essa eh uma nota de 20 reais"
#define AUDIO_100_REAIS     5   // "essa eh uma nota de 100 reais"
#define AUDIO_NAO_IDENT     6   // "nao consegui identificar"
#define AUDIO_BOAS_VINDAS   7   // "vou ajudar a identificar qual cedula de dinheiro voce tem"
#define AUDIO_50_REAIS      8   // "essa eh uma nota de 50 reais"
#define AUDIO_200_REAIS     9   // "essa eh uma nota de 200 reais"
#define AUDIO_SEM_NOTA      10   // "nenhuma nota detectada"
#define AUDIO_BAT_FRACA     11   // "bateria fraca"
#define AUDIO_BAT_DESC      12   // "bateria descarregada"

#define DEBUG_STACK 0

// ----------------- OBJETOS E ESTADO -----------------
DFRobotDFPlayerMini dfPlayer;
bool audioInicializado = false;
volatile bool audioOk = false;    // atualizado pelo diagnostico

// Os dois sensores usam o endereco 0x29, por isso cada um tem seu barramento
Adafruit_TCS34725 tcs1 = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs2 = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);
bool sensor1Ok = false;
bool sensor2Ok = false;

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

const char* identificarNota(float h, float s, float v, uint16_t c);
void tocarAudioNota(const char* nota);
void tocarAudio(uint8_t id);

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

// Mediana por insertion sort
static uint16_t mediana(uint16_t *v, uint8_t n) {
  for (uint8_t i = 1; i < n; i++) {
    uint16_t chave = v[i];
    int8_t j = (int8_t)i - 1;
    while (j >= 0 && v[j] > chave) {
      v[j + 1] = v[j];
      j--;
    }
    v[j + 1] = chave;
  }
  return v[n / 2];
}

// Tenta iniciar um sensor ate 3 vezes
static bool iniciarSensor(Adafruit_TCS34725 &sensor, TwoWire &barramento) {
  for (uint8_t t = 0; t < 3; t++) {
    if (sensor.begin(TCS34725_ADDRESS, &barramento)) {
      sensor.disable();   // fica em repouso ate a leitura
      return true;
    }
    delay(200);
  }
  return false;
}

static void criarTask(TaskFunction_t f, const char *nome, uint32_t stackBytes,
                      UBaseType_t prio, TaskHandle_t *handle, BaseType_t core) {
  if (xTaskCreatePinnedToCore(f, nome, stackBytes, NULL, prio, handle, core) != pdPASS) {
    Serial.printf("Erro ao criar a task %s\n", nome);
    for (;;) delay(1000);
  }
}

static bool verificarSensor(TwoWire &barramento) {
  barramento.beginTransmission(0x29);
  return barramento.endTransmission() == 0;
}

static bool verificarAudio() {
  for (uint8_t tentativa = 0; tentativa < 2; tentativa++) {
    // descarta eventos pendentes do modulo
    for (uint8_t i = 0; i < 16 && dfPlayer.available(); i++) {
      dfPlayer.read();
    }
    int arquivos = dfPlayer.readFileCounts();
    uint8_t comando = dfPlayer.readCommand();
    if (arquivos > 0 && comando == 0x48) {
      return true;
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  return false;
}

// Bipe simples no buzzer
static void bipe(uint16_t ligadoMs, uint16_t desligadoMs) {
  digitalWrite(BUZZER_PIN, HIGH);
  vTaskDelay(pdMS_TO_TICKS(ligadoMs));
  digitalWrite(BUZZER_PIN, LOW);
  vTaskDelay(pdMS_TO_TICKS(desligadoMs));
}

// Alerta de falha de periferico: 3 bipes longos
static void emitirAlerta() {
  for (uint8_t i = 0; i < 3; i++) bipe(500, 200);
}

// Fallback quando o DFPlayer falha (FOp01)
// Notas: 1 a 7 bipes curtos (2, 5, 10, 20, 50, 100, 200)
// Nao identificada: 1 bipe longo | Sem nota: 2 bipes longos | Bateria: 3 bipes longos
static void bipesFallback(uint8_t id) {
  uint8_t curtos = 0, longos = 0;
  switch (id) {
    case AUDIO_2_REAIS:   curtos = 1; break;
    case AUDIO_5_REAIS:   curtos = 2; break;
    case AUDIO_10_REAIS:  curtos = 3; break;
    case AUDIO_20_REAIS:  curtos = 4; break;
    case AUDIO_50_REAIS:  curtos = 5; break;
    case AUDIO_100_REAIS: curtos = 6; break;
    case AUDIO_200_REAIS: curtos = 7; break;
    case AUDIO_NAO_IDENT: longos = 1; break;
    case AUDIO_SEM_NOTA:  longos = 2; break;
    case AUDIO_BAT_FRACA:
    case AUDIO_BAT_DESC:  longos = 3; break;
    default: break;       // boas-vindas nao tem bipe
  }
  for (uint8_t i = 0; i < curtos; i++) bipe(120, 180);
  for (uint8_t i = 0; i < longos; i++) bipe(600, 250);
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

  analogWrite(LED_PIN, 0);
  analogWrite(LED2_PIN, 0);
  if (sensor1Ok) tcs1.disable();
  if (sensor2Ok) tcs2.disable();
  if (audioInicializado) dfPlayer.sleep();   // DFPlayer em modo de baixo consumo
  digitalWrite(BUZZER_PIN, LOW);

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

  Wire.begin(SDA_PIN, SCL_PIN);       // sensor 1
  Wire1.begin(SDA2_PIN, SCL2_PIN);    // sensor 2

  Serial2.begin(9600, SERIAL_8N1, DFPLAYER_RX_PIN, DFPLAYER_TX_PIN);

  pinMode(BOTAO_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  analogSetPinAttenuation(BAT_PIN, ADC_11db);   // faixa ate ~3,1 V no pino

  // LEDs comecam apagados
  pinMode(LED_PIN, OUTPUT);
  analogWrite(LED_PIN, 0);
  pinMode(LED2_PIN, OUTPUT);
  analogWrite(LED2_PIN, 0);

  if (MODO_SENSORES == 0 || MODO_SENSORES == 2) {
    sensor1Ok = iniciarSensor(tcs1, Wire);
    Serial.println(sensor1Ok ? "Sensor 1 (Wire) inicializado." : "Erro: sensor 1 nao encontrado!");
  }
  if (MODO_SENSORES == 1 || MODO_SENSORES == 2) {
    sensor2Ok = iniciarSensor(tcs2, Wire1);
    Serial.println(sensor2Ok ? "Sensor 2 (Wire1) inicializado." : "Erro: sensor 2 nao encontrado!");
  }
  if (!sensor1Ok && !sensor2Ok) {
    Serial.println("Erro: nenhum TCS34725 disponivel! Verifique as ligacoes.");
  }

  audioInicializado = dfPlayer.begin(Serial2);
  audioOk = audioInicializado;
  if (!audioInicializado) {
    Serial.println("Erro ao inicializar o DFPlayer (verifique conexoes e cartao SD)");
  } else {
    Serial.println("DFPlayer inicializado.");
    dfPlayer.setTimeOut(300);   // limita a espera das consultas ao modulo
    dfPlayer.volume(30);        // 0 a 30
  }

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
    tocarAudio(AUDIO_BOAS_VINDAS);
  }

  // Core 1: leitura e processamento | Core 0: energia e diagnostico
  //         funcao             nome               stack prio handle                      core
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
  uint16_t vr[N_AMOSTRAS], vg[N_AMOSTRAS], vb[N_AMOSTRAS], vc[N_AMOSTRAS];
  uint16_t r, g, b, c;

  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (!sensor1Ok && !sensor2Ok) {   // evita divisao por zero
      imprimirAguardando();
      continue;
    }

    logSerial("=========================================");
    logSerial("LEITURA INICIADA: mantenha a nota parada no sensor...");

    xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);

    // 1. Acende os LEDs dos sensores em uso
    if (sensor1Ok) analogWrite(LED_PIN, LED_DUTY);
    if (sensor2Ok) analogWrite(LED2_PIN, LED2_DUTY);

    // 2. Espera a luz estabilizar
    vTaskDelay(pdMS_TO_TICKS(ESTABILIZACAO_LED_MS));

    // 3. Ativa os sensores
    if (sensor1Ok) tcs1.enable();
    if (sensor2Ok) tcs2.enable();

    // Leitura descartada (garante um ciclo de integracao novo)
    if (sensor1Ok) tcs1.getRawData(&r, &g, &b, &c);
    if (sensor2Ok) tcs2.getRawData(&r, &g, &b, &c);

    bool saturado = false;

    for (uint8_t i = 0; i < N_AMOSTRAS; i++) {
      uint32_t somaR = 0, somaG = 0, somaB = 0, somaC = 0;
      uint8_t  nSensores = 0;

      if (sensor1Ok) {
        tcs1.getRawData(&r, &g, &b, &c);
        if (r >= CONTAGEM_MAXIMA || g >= CONTAGEM_MAXIMA ||
            b >= CONTAGEM_MAXIMA || c >= CONTAGEM_MAXIMA) saturado = true;
        somaR += r; somaG += g; somaB += b; somaC += c;
        nSensores++;
      }
      if (sensor2Ok) {
        tcs2.getRawData(&r, &g, &b, &c);
        if (r >= CONTAGEM_MAXIMA || g >= CONTAGEM_MAXIMA ||
            b >= CONTAGEM_MAXIMA || c >= CONTAGEM_MAXIMA) saturado = true;
        somaR += r; somaG += g; somaB += b; somaC += c;
        nSensores++;
      }

      // com um sensor so, a media e o proprio valor
      vr[i] = somaR / nSensores;
      vg[i] = somaG / nSensores;
      vb[i] = somaB / nSensores;
      vc[i] = somaC / nSensores;

      if (ESPERA_EXTRA_AMOSTRA_MS > 0) vTaskDelay(pdMS_TO_TICKS(ESPERA_EXTRA_AMOSTRA_MS));
    }

    // 4. Desativa os sensores
    if (sensor1Ok) tcs1.disable();
    if (sensor2Ok) tcs2.disable();

    // 5. Apaga os LEDs
    analogWrite(LED_PIN, 0);
    analogWrite(LED2_PIN, 0);

    xSemaphoreGive(xMutexPerifericos);

    DadosSensor_t med;
    med.r = mediana(vr, N_AMOSTRAS);
    med.g = mediana(vg, N_AMOSTRAS);
    med.b = mediana(vb, N_AMOSTRAS);
    med.c = mediana(vc, N_AMOSTRAS);
    med.saturado = saturado;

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
        tocarAudioNota("Nenhuma Nota");
        imprimirAguardando();
      } else if (d.saturado) {
        tocarAudioNota("Nao identificada");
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
  float h, s, v;

  for (;;) {
    if (xQueueReceive(xFilaParaHSB, &dados, portMAX_DELAY) == pdTRUE) {

      if (dados.c == 0) {
        h = 0; s = 0; v = 0;
      } else {
        float R = (float)dados.r / dados.c;
        float G = (float)dados.g / dados.c;
        float B = (float)dados.b / dados.c;

        float max_val = max(R, max(G, B));
        float min_val = min(R, min(G, B));
        float delta = max_val - min_val;

        v = max_val;
        s = (max_val == 0) ? 0 : (delta / max_val);

        if (delta == 0) {
          h = 0;
        } else if (max_val == R) {
          h = 60.0f * fmodf(((G - B) / delta), 6.0f);
        } else if (max_val == G) {
          h = 60.0f * (((B - R) / delta) + 2.0f);
        } else {
          h = 60.0f * (((R - G) / delta) + 4.0f);
        }
        if (h < 0) h += 360.0f;
      }

      const char *nota = identificarNota(h, s, v, dados.c);

      if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
        Serial.print("H: "); Serial.print(h, 1);
        Serial.print(" | S: "); Serial.print(s, 2);
        Serial.print(" | V: "); Serial.print(v, 2);
        Serial.print(" || Resultado: "); Serial.println(nota);
        xSemaphoreGive(xMutexSerial);
      }

      tocarAudioNota(nota);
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

    bool estadoSensor1 = (MODO_SENSORES == 1) || (sensor1Ok && verificarSensor(Wire));
    bool estadoSensor2 = (MODO_SENSORES == 0) || (sensor2Ok && verificarSensor(Wire1));
    bool estadoAudio   = audioInicializado && verificarAudio();
    audioOk = estadoAudio;   // ativa ou desativa o fallback no buzzer

    xSemaphoreGive(xMutexPerifericos);

    if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
      Serial.println("=========================");
      Serial.println("DIAGNOSTICO DO VCASH");
      if (MODO_SENSORES != 1) {
        Serial.print("Sensor 1: ");
        Serial.println(estadoSensor1 ? "OK" : "FALHA");
      }
      if (MODO_SENSORES != 0) {
        Serial.print("Sensor 2: ");
        Serial.println(estadoSensor2 ? "OK" : "FALHA");
      }
      Serial.print("DFPlayer: ");
      Serial.println(estadoAudio ? "OK" : "FALHA (usando buzzer)");
      Serial.println("=========================");
      xSemaphoreGive(xMutexSerial);
    }

    if (!estadoSensor1 || !estadoSensor2 || !estadoAudio) {
      emitirAlerta();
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
          tocarAudio(AUDIO_BAT_DESC);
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
          tocarAudio(AUDIO_BAT_FRACA);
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
// Toca um audio pelo numero. Se o DFPlayer falhar, usa o buzzer.
void tocarAudio(uint8_t id) {
  xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);

  if (audioOk) {
    dfPlayer.playMp3Folder(id);   // toca /mp3/000X.mp3
  } else {
    bipesFallback(id);
  }

  xSemaphoreGive(xMutexPerifericos);

  // mede o tempo entre o botao e o comando de audio (RNF03)
  if (tempoBotaoMs != 0 && id != AUDIO_BAT_FRACA && id != AUDIO_BAT_DESC) {
    uint32_t dt = millis() - tempoBotaoMs;
    tempoBotaoMs = 0;
    if (xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(100)) == pdTRUE) {
      Serial.printf("Tempo botao -> comando de audio: %u ms\n", dt);
      xSemaphoreGive(xMutexSerial);
    }
  }

  registrarAtividade();
}

// Converte o nome da nota no numero do audio
void tocarAudioNota(const char* nota) {
  uint8_t id;
  if      (strcmp(nota, "R$ 2,00")   == 0) id = AUDIO_2_REAIS;
  else if (strcmp(nota, "R$ 5,00")   == 0) id = AUDIO_5_REAIS;
  else if (strcmp(nota, "R$ 10,00")  == 0) id = AUDIO_10_REAIS;
  else if (strcmp(nota, "R$ 20,00")  == 0) id = AUDIO_20_REAIS;
  else if (strcmp(nota, "R$ 50,00")  == 0) id = AUDIO_50_REAIS;
  else if (strcmp(nota, "R$ 100,00") == 0) id = AUDIO_100_REAIS;
  else if (strcmp(nota, "R$ 200,00") == 0) id = AUDIO_200_REAIS;
  else if (strcmp(nota, "Nenhuma Nota") == 0) id = AUDIO_SEM_NOTA;
  else id = AUDIO_NAO_IDENT;
  tocarAudio(id);
}

// ----------------- CLASSIFICACAO -----------------
// Faixas de H, S e C levantadas na calibracao
const char* identificarNota(float h, float s, float v, uint16_t c) {

  // intensidade muito baixa
  if (c < 45) {
    return "Nenhuma Nota";
  }

  // --- R$ 20,00 ---
  if (h >= 130.0f && h <= 158.0f &&
      s >= 0.18f && s <= 0.40f) {
    return "R$ 20,00";
  }

  // --- R$ 50,00 ---
  if (h >= 160.0f && h <= 174.0f &&
      s >= 0.25f && s <= 0.50f) {
    return "R$ 50,00";
  }

  // --- R$ 10,00 ---
  if (h >= 178.0f && h <= 191.0f &&
      s >= 0.30f && s < 0.48f) {
    return "R$ 10,00";
  }

  // --- R$ 5,00 ---
  if (h >= 194.0f && h <= 202.0f &&
      s >= 0.39f && s < 0.49f && c >= 110) {
    return "R$ 5,00";
  }

  if (h >= 186.0f && h <= 194.0f &&
      s >= 0.50f && s <= 0.70f && c <= 100) {
    return "R$ 5,00";
  }

  // --- R$ 2,00 ---
  if (h >= 194.5f && h <= 202.0f &&
      s >= 0.50f && s <= 0.65f &&
      c >= 60 && c <= 112) {
    return "R$ 2,00";
  }

  // --- R$ 100,00 ---
  if (h >= 188.0f && h <= 197.0f &&
      s >= 0.50f && s <= 0.70f &&
      c >= 120) {
    return "R$ 100,00";
  }

  // --- R$ 200,00 ---
  // Audio 0009 ja existe. Falta calibrar a faixa e descomentar.
  // if (h >= ... && h <= ... && s >= ... && s <= ...) {
  //   return "R$ 200,00";
  // }

  return "Nao identificada";
}