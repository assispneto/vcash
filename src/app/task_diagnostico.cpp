#include <Arduino.h>
#include "app_config.h"
#include "hal_cor.h"
#include "hal_audio.h"
#include "console.h"
#include "recursos.h"
#include "tarefas.h"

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
