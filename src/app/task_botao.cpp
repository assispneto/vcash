#include <Arduino.h>
#include "pinout.h"
#include "app_config.h"
#include "tarefas.h"

// ----------------- TASK BOTAO -----------------
// Varre o botao a cada 10 ms com debounce e pede uma leitura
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
      if (estadoEstavel == LOW) {
        solicitarLeitura();
      }
    }
    vTaskDelayUntil(&ultimoWake, pdMS_TO_TICKS(PERIODO_BOTAO_MS));
  }
}
