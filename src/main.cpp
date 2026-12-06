// ----------------------------------------------------
// VCash: identificador de cedulas com retorno sonoro
// ----------------------------------------------------

// O main so monta o sistema (composition root):
//   1. inicia console e hardware
//   2. cria filas, mutex e tasks
//   3. entrega o controle ao FreeRTOS
// Toda a logica fica em src/app, lib/core_* e lib/hal_*.
#include <Arduino.h>

#include "mensagens.h"
#include "versao.h"

#include "app/console.h"    // monitor serial seguro
#include "app/recursos.h"   // filas, mutex e atividade
#include "app/sistema.h"    // iniciarHardware
#include "app/tarefas.h"    // criarTarefas e solicitarLeitura
#include "app/voz.h"        // tocarMensagem

void setup() {
  console::iniciar(115200);
  console::printf("%s v%s (compilado em %s %s)", FIRMWARE_NOME, FIRMWARE_VERSAO, __DATE__, __TIME__);

  bool acordouPeloBotao = iniciarHardware();

  if (!criarRecursos()) {
    console::println("Erro ao criar recursos do FreeRTOS");
    for (;;) delay(1000);
  }

  registrarAtividade();

  // Ligou normalmente: boas-vindas. Acordou pelo botao: le direto.
  if (!acordouPeloBotao) {
    tocarMensagem(Mensagem::BoasVindas);
  }

  criarTarefas();

  if (acordouPeloBotao) {
    solicitarLeitura();
  }

  console::println("Pressione o botao para fazer UMA leitura...");
}

void loop() {
  vTaskDelete(NULL);   // todo o trabalho fica nas tasks
}
