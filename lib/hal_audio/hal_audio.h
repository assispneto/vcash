// ----------------------------------------------------
// Camada HAL: saida sonora (DFPlayer Mini e buzzer)
// ----------------------------------------------------

// O modulo so sabe tocar faixas e bipes.
// O significado de cada faixa fica na aplicacao (mensagens.h).
// Quem chama deve estar com o mutex de perifericos.
#pragma once
#include <stdint.h>

namespace audio {

// Configuracao recebida de fora
struct Config {
  uint8_t  pinoRx;      // RX do ESP32 (liga no TX do DFPlayer)
  uint8_t  pinoTx;      // TX do ESP32 (liga no RX do DFPlayer)
  uint8_t  volume;      // 0 a 30
  uint16_t timeoutMs;   // espera maxima nas consultas ao modulo
};

// Inicia a Serial2 e o DFPlayer. Retorna true se o modulo respondeu.
bool iniciar(const Config &cfg);

// Toca o arquivo /mp3/000X.mp3 do cartao microSD
void tocar(uint8_t faixa);

// Consulta o modulo e o cartao. Atualiza o estado de operante().
bool verificar();

// Ultimo estado conhecido do DFPlayer
bool operante();

// Coloca o DFPlayer em modo de baixo consumo
void dormir();

}  // namespace audio

namespace buzzer {

// Configura o pino do buzzer (comeca desligado)
void iniciar(uint8_t pino);

// Sequencia de bipes curtos seguidos de bipes longos
void sequencia(uint8_t curtos, uint8_t longos);

// Alerta de falha de periferico: 3 bipes longos
void alerta();

// Garante o buzzer desligado
void desligar();

}  // namespace buzzer