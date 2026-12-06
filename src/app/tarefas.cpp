#include "app_config.h"
#include "recursos.h"
#include "tarefas.h"

// Tabela unica de criacao das tasks.
// Core 1: leitura e processamento | Core 0: energia e diagnostico
void criarTarefas() {
  //         funcao             nome               pilha         prioridade        handle                     core
  criarTask(vTaskBotao,         "TaskBotao",       STACK_BOTAO,  PRIO_BOTAO,       &xTaskBotaoHandle,         CORE_USUARIO);
  criarTask(vTaskLeitura,       "TaskLeitura",     STACK_PADRAO, PRIO_LEITURA,     &xTaskLeituraHandle,       CORE_USUARIO);
  criarTask(vTaskProcessamento, "TaskProcessa",    STACK_PADRAO, PRIO_PROCESSA,    &xTaskProcessamentoHandle, CORE_USUARIO);
  criarTask(vTaskCalcRGBtoHSB,  "TaskCalcHSB",     STACK_PADRAO, PRIO_HSB,         &xTaskCalcRGBtoHSBHandle,  CORE_USUARIO);
  criarTask(vTaskEnergia,       "TaskEnergia",     STACK_PADRAO, PRIO_ENERGIA,     &xTaskEnergiaHandle,       CORE_MANUTENCAO);
  criarTask(vTaskDiagnostico,   "TaskDiagnostico", STACK_PADRAO, PRIO_DIAGNOSTICO, &xTaskDiagnosticoHandle,   CORE_MANUTENCAO);
}
