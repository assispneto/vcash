#include <Arduino.h>
#include "core_estatistica.h"
#include "hal_cor.h"
#include "console.h"
#include "recursos.h"
#include "tarefas.h"

// Marca o aperto e acorda a TaskLeitura
void solicitarLeitura() {
  if (xTaskLeituraHandle == NULL) return;   // task ainda nao criada
  registrarAperto();
  registrarAtividade();
  xTaskNotifyGive(xTaskLeituraHandle);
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
