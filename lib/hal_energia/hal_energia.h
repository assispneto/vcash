// ----------------------------------------------------
// Camada HAL: energia (bateria, memoria NVS e deep sleep)
// ----------------------------------------------------

// Mede a bateria, guarda o historico de desligamentos na
// memoria nao volatil e controla o deep sleep do ESP32.
#pragma once
#include <stdint.h>

namespace energia {

// Configuracao recebida de fora
struct Config {
  uint8_t pinoBateria;     // entrada ADC ligada ao divisor de tensao
  float   fatorDivisor;    // tensao real / tensao no pino
  uint8_t pinoDespertar;   // pino RTC que acorda o ESP32 (nivel baixo)
};

// Dados guardados na memoria nao volatil (sobrevivem a falta de energia)
struct Historico {
  uint32_t desligamentosCriticos;   // vezes que desligou por bateria critica
  uint32_t ultimaTensaoMv;          // tensao no ultimo desligamento
};

// Configura o ADC e trata o despertar. Chamar no inicio do setup.
// Retorna true se o ESP32 acordou pelo botao.
bool iniciar(const Config &cfg);

// O ultimo deep sleep foi causado por bateria critica
bool dormiuPorBateria();

// Tensao da bateria em mV (media de varias leituras)
uint32_t lerBateriaMv();

// Le e grava o historico na memoria nao volatil
Historico lerHistorico();
void registrarDesligamentoCritico(uint32_t tensaoMv);

// Configura o despertar pelo botao e entra em deep sleep.
// Nao retorna: o ESP32 reinicia ao acordar.
[[noreturn]] void dormir(bool porBateria);

}  // namespace energia