#include "recursos.h"

// ---------------- FILAS E MUTEX ----------------
QueueHandle_t     xFilaCores        = NULL;
QueueHandle_t     xFilaParaHSB      = NULL;
SemaphoreHandle_t xMutexPerifericos = NULL;

// ---------------- HANDLES DAS TASKS ----------------
TaskHandle_t xTaskBotaoHandle         = NULL;
TaskHandle_t xTaskLeituraHandle       = NULL;
TaskHandle_t xTaskProcessamentoHandle = NULL;
TaskHandle_t xTaskCalcRGBtoHSBHandle  = NULL;
TaskHandle_t xTaskDiagnosticoHandle   = NULL;
TaskHandle_t xTaskEnergiaHandle       = NULL;

// ---------------- ESTADO INTERNO ----------------
static constexpr UBaseType_t TAMANHO_FILA = 5;

static volatile uint32_t ultimaAtividadeMs = 0;   // ultimo uso (botao ou audio)
static volatile uint32_t instanteApertoMs  = 0;   // para medir o tempo de resposta

// ---------------- FUNCOES ----------------

bool criarRecursos() {
  xFilaCores        = xQueueCreate(TAMANHO_FILA, sizeof(DadosSensor_t));
  xFilaParaHSB      = xQueueCreate(TAMANHO_FILA, sizeof(DadosSensor_t));
  xMutexPerifericos = xSemaphoreCreateMutex();
  return xFilaCores != NULL && xFilaParaHSB != NULL && xMutexPerifericos != NULL;
}

void criarTask(TaskFunction_t funcao, const char *nome, uint32_t pilhaBytes,
               UBaseType_t prioridade, TaskHandle_t *handle, BaseType_t core) {
  if (xTaskCreatePinnedToCore(funcao, nome, pilhaBytes, NULL, prioridade, handle, core) != pdPASS) {
    Serial.printf("Erro ao criar a task %s\n", nome);
    for (;;) delay(1000);
  }
}

void registrarAtividade() {
  ultimaAtividadeMs = millis();
}

uint32_t msSemAtividade() {
  return millis() - ultimaAtividadeMs;
}

void registrarAperto() {
  instanteApertoMs = millis();
}

uint32_t consumirTempoDoAperto() {
  if (instanteApertoMs == 0) return 0;
  uint32_t dt = millis() - instanteApertoMs;
  instanteApertoMs = 0;
  return dt;
}
