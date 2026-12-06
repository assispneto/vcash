// ----------------------------------------------------
// Aplicacao: as 6 tasks do VCash
// ----------------------------------------------------

// Cada task mora no seu proprio arquivo task_*.cpp.
// Este cabecalho e a unica porta de entrada para elas.
//
//  Core 1 (usuario):     Botao -> Leitura -> Processamento -> CalcHSB
//  Core 0 (manutencao):  Energia, Diagnostico
#pragma once

// Cria todas as tasks. Chamar depois de criarRecursos().
void criarTarefas();

// Pede uma leitura (botao ou despertar pelo botao)
void solicitarLeitura();

// ---------------- FUNCOES DAS TASKS ----------------
void vTaskBotao(void *pvParameters);           // task_botao.cpp
void vTaskLeitura(void *pvParameters);         // task_leitura.cpp
void vTaskProcessamento(void *pvParameters);   // task_processamento.cpp
void vTaskCalcRGBtoHSB(void *pvParameters);    // task_calc_hsb.cpp
void vTaskDiagnostico(void *pvParameters);     // task_diagnostico.cpp
void vTaskEnergia(void *pvParameters);         // task_energia.cpp
