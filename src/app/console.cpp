#include <Arduino.h>
#include <stdarg.h>
#include "app_config.h"
#include "console.h"

namespace console {

// ---------------- ESTADO INTERNO ----------------
static SemaphoreHandle_t mutexSerial = NULL;

static constexpr uint32_t ESPERA_MUTEX_MS = 100;   // desiste se o serial estiver ocupado
static constexpr size_t   TAMANHO_LINHA   = 160;   // maior mensagem formatada

// ---------------- INTERFACE PUBLICA ----------------

void iniciar(uint32_t velocidade) {
  Serial.begin(velocidade);
  mutexSerial = xSemaphoreCreateMutex();
}

void println(const char *texto) {
  if (mutexSerial == NULL) return;
  if (xSemaphoreTake(mutexSerial, pdMS_TO_TICKS(ESPERA_MUTEX_MS)) == pdTRUE) {
    Serial.println(texto);
    xSemaphoreGive(mutexSerial);
  }
}

void printf(const char *formato, ...) {
  char linha[TAMANHO_LINHA];
  va_list argumentos;
  va_start(argumentos, formato);
  vsnprintf(linha, sizeof(linha), formato, argumentos);
  va_end(argumentos);
  println(linha);
}

void aguardando() {
  println("-> Pressione o botao para uma nova leitura.");
  println("=========================================");
}

void pilha(const char *nomeTask) {
#if DEBUG_STACK
  printf("[stack] %s livre minimo: %u bytes", nomeTask,
         (unsigned)uxTaskGetStackHighWaterMark(NULL));
#else
  (void)nomeTask;   // evita aviso de parametro nao usado
#endif
}

void esvaziar() {
  Serial.flush();
}

}  // namespace console
