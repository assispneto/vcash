#include <Arduino.h>
#include "app_config.h"
#include "mensagens.h"
#include "console.h"
#include "recursos.h"
#include "voz.h"
#include "tarefas.h"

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
