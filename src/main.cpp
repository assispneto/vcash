#include <Arduino.h>

#include "pinout.h"       // mapa de pinos
#include "app_config.h"   // tempos e limites

#include "core_estatistica.h"     // mediana
#include "core_classificador.h"   // HSV e base de calibracao
#include "hal_cor.h"              // sensores de cor e LEDs
#include "hal_audio.h"            // DFPlayer e buzzer
#include "hal_energia.h"          // bateria, NVS e deep sleep
#include "mensagens.h"            // catalogo de audios do cartao SD

#include "app/console.h"    // monitor serial seguro
#include "app/recursos.h"   // filas, mutex, handles e atividade
#include "app/voz.h"        // tocarMensagem
#include "app/sistema.h"    // iniciarHardware e entrarDeepSleep

void vTaskBotao(void *pvParameters);
void vTaskLeitura(void *pvParameters);
void vTaskProcessamento(void *pvParameters);
void vTaskCalcRGBtoHSB(void *pvParameters);
void vTaskDiagnostico(void *pvParameters);
void vTaskEnergia(void *pvParameters);

// ----------------- SETUP -----------------
void setup() {
  console::iniciar(115200);

  bool acordouPeloBotao = iniciarHardware();

  if (!criarRecursos()) {
    console::println("Erro ao criar recursos do FreeRTOS");
    for (;;) delay(1000);
  }

  registrarAtividade();

  // Ao ligar normalmente toca boas-vindas. Ao acordar pelo botao, ja faz a leitura.
  if (!acordouPeloBotao) {
    tocarMensagem(Mensagem::BoasVindas);
  }

  // Core 1: leitura e processamento | Core 0: energia e diagnostico
  //         funcao             nome               pilha         prioridade        handle                     core
  criarTask(vTaskBotao,         "TaskBotao",       STACK_BOTAO,  PRIO_BOTAO,       &xTaskBotaoHandle,         CORE_USUARIO);
  criarTask(vTaskLeitura,       "TaskLeitura",     STACK_PADRAO, PRIO_LEITURA,     &xTaskLeituraHandle,       CORE_USUARIO);
  criarTask(vTaskProcessamento, "TaskProcessa",    STACK_PADRAO, PRIO_PROCESSA,    &xTaskProcessamentoHandle, CORE_USUARIO);
  criarTask(vTaskCalcRGBtoHSB,  "TaskCalcHSB",     STACK_PADRAO, PRIO_HSB,         &xTaskCalcRGBtoHSBHandle,  CORE_USUARIO);
  criarTask(vTaskEnergia,       "TaskEnergia",     STACK_PADRAO, PRIO_ENERGIA,     &xTaskEnergiaHandle,       CORE_MANUTENCAO);
  criarTask(vTaskDiagnostico,   "TaskDiagnostico", STACK_PADRAO, PRIO_DIAGNOSTICO, &xTaskDiagnosticoHandle,   CORE_MANUTENCAO);

  if (acordouPeloBotao) {
    registrarAperto();
    xTaskNotifyGive(xTaskLeituraHandle);
  }

  console::println("Pressione o botao para fazer UMA leitura...");
}

void loop() {
  vTaskDelete(NULL);   // todo o trabalho fica nas tasks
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
        registrarAperto();
        registrarAtividade();
        xTaskNotifyGive(xTaskLeituraHandle);
      }
    }
    vTaskDelayUntil(&ultimoWake, pdMS_TO_TICKS(PERIODO_BOTAO_MS));
  }
}

// ----------------- TASK LEITURA -----------------
// Espera o botao, adquire as amostras e envia a mediana
void vTaskLeitura(void *pvParameters) {
  cor::Amostras amostras;

  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (!cor::disponivel()) {
      console::aguardando();
      continue;
    }

    console::println("=========================================");
    console::println("LEITURA INICIADA: mantenha a nota parada no sensor...");

    {
      Trava trava(xMutexPerifericos);   // acesso exclusivo aos perifericos
      cor::adquirir(amostras);
    }

    // mediana de cada canal descarta amostras com ruido
    DadosSensor_t med;
    med.r = mediana(amostras.r, amostras.n);
    med.g = mediana(amostras.g, amostras.n);
    med.b = mediana(amostras.b, amostras.n);
    med.c = mediana(amostras.c, amostras.n);
    med.saturado = amostras.saturado;

    ulTaskNotifyTake(pdTRUE, 0);   // descarta apertos feitos durante a leitura

    if (xQueueSend(xFilaCores, &med, pdMS_TO_TICKS(100)) != pdTRUE) {
      console::println("Erro: fila de cores cheia, leitura descartada.");
      console::aguardando();
    }
    console::pilha("Leitura");
  }
}

// ----------------- TASK PROCESSAMENTO -----------------
// Valida a leitura: sem nota ou saturada
void vTaskProcessamento(void *pvParameters) {
  DadosSensor_t d;

  for (;;) {
    if (xQueueReceive(xFilaCores, &d, portMAX_DELAY) != pdTRUE) continue;

    bool semNota = (d.c < LIMITE_PROXIMIDADE);
    const char *estado = semNota    ? "Distante / Sem nota"
                       : d.saturado ? "SATURADA: reduza ganho/integracao/LED"
                                    : "Calculando...";
    console::printf("R: %u | G: %u | B: %u | C: %u || Leitura: %s", d.r, d.g, d.b, d.c, estado);

    if (semNota) {
      tocarMensagem(Mensagem::SemNota);
      console::aguardando();
    } else if (d.saturado) {
      tocarMensagem(Mensagem::NaoIdentificada);
      console::aguardando();
    } else if (xQueueSend(xFilaParaHSB, &d, pdMS_TO_TICKS(100)) != pdTRUE) {
      console::println("Erro: fila HSB cheia, leitura descartada.");
      console::aguardando();
    }
    console::pilha("Processamento");
  }
}

// ----------------- TASK RGB -> HSB -----------------
// Converte para HSV, classifica a cedula e anuncia
void vTaskCalcRGBtoHSB(void *pvParameters) {
  DadosSensor_t dados;

  for (;;) {
    if (xQueueReceive(xFilaParaHSB, &dados, portMAX_DELAY) != pdTRUE) continue;

    CorHsv cor = rgbParaHsv(dados.r, dados.g, dados.b, dados.c);
    Cedula cedula = classificar(cor, dados.c);

    console::printf("H: %.1f | S: %.2f | V: %.2f || Resultado: %s",
                    cor.h, cor.s, cor.v, nomeCedula(cedula));

    tocarMensagem(mensagemDaCedula(cedula));
    console::aguardando();
    console::pilha("CalcHSB");
  }
}

// ----------------- TASK DIAGNOSTICO -----------------
// Verifica sensores e DFPlayer a cada 30 s e alerta em caso de falha
void vTaskDiagnostico(void *pvParameters) {
  TickType_t ultimoWake = xTaskGetTickCount();

  for (;;) {
    bool estadoSensor1, estadoSensor2, estadoAudio;
    {
      Trava trava(xMutexPerifericos);
      estadoSensor1 = !cor::emUso(1) || cor::responde(1);
      estadoSensor2 = !cor::emUso(2) || cor::responde(2);
      estadoAudio   = audio::verificar();   // tambem ativa ou desativa o fallback
    }

    console::println("=========================");
    console::println("DIAGNOSTICO DO VCASH");
    if (cor::emUso(1)) console::printf("Sensor 1: %s", estadoSensor1 ? "OK" : "FALHA");
    if (cor::emUso(2)) console::printf("Sensor 2: %s", estadoSensor2 ? "OK" : "FALHA");
    console::printf("DFPlayer: %s", estadoAudio ? "OK" : "FALHA (usando buzzer)");
    console::println("=========================");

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
      uint32_t mv = energia::lerBateriaMv();
      console::printf("Bateria: %u mV", (unsigned)mv);

      if (mv < BAT_AUSENTE_MV) {
        // leitura impossivel para a celula: divisor desligado
        if (!divisorAusente) console::println("Aviso: leitura de bateria invalida, monitoramento ignorado.");
        divisorAusente = true;
      } else if (mv < BAT_CRITICA_MV) {
        // confirma depois de 2 s para evitar queda momentanea durante o audio
        vTaskDelay(pdMS_TO_TICKS(2000));
        mv = energia::lerBateriaMv();
        if (mv < BAT_CRITICA_MV && mv >= BAT_AUSENTE_MV) {
          tocarMensagem(Mensagem::BateriaDescarregada);
          vTaskDelay(pdMS_TO_TICKS(3000));             // espera o audio terminar
          energia::registrarDesligamentoCritico(mv);   // salva na memoria nao volatil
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
    if (msSemAtividade() >= INATIVIDADE_MS) {
      entrarDeepSleep(false);
    }

    segundos += PERIODO_ENERGIA_MS / 1000;
    vTaskDelayUntil(&ultimoWake, pdMS_TO_TICKS(PERIODO_ENERGIA_MS));
  }
}
