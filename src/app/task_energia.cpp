#include <Arduino.h>
#include "app_config.h"
#include "mensagens.h"
#include "hal_energia.h"
#include "console.h"
#include "recursos.h"
#include "voz.h"
#include "sistema.h"
#include "tarefas.h"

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
