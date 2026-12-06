#include <Arduino.h>
#include "core_classificador.h"
#include "mensagens.h"
#include "console.h"
#include "recursos.h"
#include "voz.h"
#include "tarefas.h"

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
