// ----------------------------------------------------
// Aplicacao: recursos do FreeRTOS compartilhados
// ----------------------------------------------------

// Filas, mutex de perifericos, handles das tasks e o
// registro de atividade (usado no deep sleep por inatividade).
#pragma once
#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// Leitura que viaja pelas filas (copiada por valor)
struct DadosSensor_t {
  uint16_t r;
  uint16_t g;
  uint16_t b;
  uint16_t c;
  bool saturado;   // algum sensor saturou em alguma amostra
};

// ---------------- FILAS E MUTEX ----------------
extern QueueHandle_t     xFilaCores;          // TaskLeitura  -> TaskProcessa
extern QueueHandle_t     xFilaParaHSB;        // TaskProcessa -> TaskCalcHSB
extern SemaphoreHandle_t xMutexPerifericos;   // I2C, UART, LEDs e buzzer

// ---------------- HANDLES DAS TASKS ----------------
extern TaskHandle_t xTaskBotaoHandle;
extern TaskHandle_t xTaskLeituraHandle;
extern TaskHandle_t xTaskProcessamentoHandle;
extern TaskHandle_t xTaskCalcRGBtoHSBHandle;
extern TaskHandle_t xTaskDiagnosticoHandle;
extern TaskHandle_t xTaskEnergiaHandle;

// Cria filas e mutex. Retorna false se faltar memoria.
bool criarRecursos();

// Cria uma task fixa em um core. Trava o sistema se falhar.
void criarTask(TaskFunction_t funcao, const char *nome, uint32_t pilhaBytes,
               UBaseType_t prioridade, TaskHandle_t *handle, BaseType_t core);

// ---------------- TRAVA (RAII) ----------------
// Pega o mutex ao ser criada e devolve sozinha ao sair do bloco.
// Assim e impossivel esquecer o xSemaphoreGive.
//
//   {
//     Trava trava(xMutexPerifericos);
//     cor::adquirir(amostras);
//   }   // <- mutex devolvido aqui
class Trava {
 public:
  explicit Trava(SemaphoreHandle_t mutex) : mutex_(mutex) {
    xSemaphoreTake(mutex_, portMAX_DELAY);
  }
  ~Trava() { xSemaphoreGive(mutex_); }

  // uma trava nao pode ser copiada (devolveria o mutex duas vezes)
  Trava(const Trava &) = delete;
  Trava &operator=(const Trava &) = delete;

 private:
  SemaphoreHandle_t mutex_;
};

// ---------------- ATIVIDADE ----------------
void     registrarAtividade();       // marca uso do sistema
uint32_t msSemAtividade();           // tempo desde o ultimo uso

void     registrarAperto();          // marca o instante do botao
uint32_t consumirTempoDoAperto();    // ms desde o botao (0 se nao houve) e zera
