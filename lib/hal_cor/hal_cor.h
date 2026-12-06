// ----------------------------------------------------
// Camada HAL: sensores de cor TCS34725 e iluminacao
// ----------------------------------------------------

// Controla os dois sensores (um por barramento I2C) e os LEDs.
// Entrega amostras brutas: o processamento fica com quem chama.
#pragma once
#include <stdint.h>

namespace cor {

    constexpr uint8_t MAX_AMOSTRAS = 15;   // limite do vetor de amostras

    // Configuracao recebida de fora (pinos e ajustes)
    struct Config {
    uint8_t  sda1, scl1;          // barramento do sensor 1 (Wire)
    uint8_t  sda2, scl2;          // barramento do sensor 2 (Wire1)
    uint8_t  led1, led2;          // pinos dos LEDs
    uint8_t  dutyLed1, dutyLed2;  // brilho dos LEDs (0-255)
    uint8_t  modo;                // 0 = sensor 1, 1 = sensor 2, 2 = ambos
    uint8_t  nAmostras;           // amostras por leitura (ate MAX_AMOSTRAS)
    uint32_t estabilizacaoMs;     // espera da luz antes de ler
    uint32_t esperaExtraMs;       // pausa extra entre amostras
    };

    // Resultado de uma aquisicao (media entre os sensores em cada amostra)
    struct Amostras {
    uint16_t r[MAX_AMOSTRAS];
    uint16_t g[MAX_AMOSTRAS];
    uint16_t b[MAX_AMOSTRAS];
    uint16_t c[MAX_AMOSTRAS];
    uint8_t  n;          // quantidade de amostras validas
    bool     saturado;   // algum canal saturou em alguma amostra
    };

    // Inicia barramentos, LEDs e sensores. Chamar uma vez no setup.
    void iniciar(const Config &cfg);

    // Pelo menos um sensor iniciou
    bool disponivel();

    // O sensor (1 ou 2) faz parte do modo configurado
    bool emUso(uint8_t sensor);

    // O sensor (1 ou 2) iniciou e responde no barramento
    bool responde(uint8_t sensor);

    // Faz a aquisicao completa: LEDs, estabilizacao e amostras.
    // Quem chama deve estar com o mutex de perifericos.
    void adquirir(Amostras &saida);

    // Apaga os LEDs e coloca os sensores em repouso
    void desligar();

}