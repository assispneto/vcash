// ----------------------------------------------------
// Parametros de comportamento
// ----------------------------------------------------

// Tempos, limites e ajustes. Os pinos ficam em pinout.h.
#pragma once
#include <stdint.h>

// ----------------- SENSORES -----------------
// 0 = so sensor 1, 1 = so sensor 2, 2 = os dois com media
constexpr uint8_t  MODO_SENSORES           = 2;
constexpr uint8_t  TCS_ENDERECO            = 0x29;

constexpr uint16_t LIMITE_PROXIMIDADE      = 150;                       // C abaixo disso = sem nota
constexpr uint32_t CONTAGEM_MAXIMA         = 1024UL * (256 - 0xEB);     // saturacao com integracao de 50 ms
constexpr uint8_t  N_AMOSTRAS              = 7;                         // amostras por leitura
constexpr uint32_t ESPERA_EXTRA_AMOSTRA_MS = 0;                         // pausa extra entre amostras
constexpr uint8_t  LED_DUTY                = 80;                        // brilho do led 1 (0-255)
constexpr uint8_t  LED2_DUTY               = 80;                        // brilho do led 2 (0-255)
constexpr uint32_t ESTABILIZACAO_LED_MS    = 10;                        // espera da luz antes de ler


// ----------------- BOTAO -----------------
constexpr uint32_t PERIODO_BOTAO_MS        = 10;     // periodo de varredura
constexpr uint8_t  DEBOUNCE_AMOSTRAS       = 3;      // leituras iguais para validar


// ----------------- ENERGIA -----------------
constexpr float    FATOR_DIVISOR           = 2.0f;   // divisor 100k + 100k
constexpr uint32_t BAT_FRACA_MV            = 3500;   // aviso de bateria fraca
constexpr uint32_t BAT_CRITICA_MV          = 3300;   // desliga em deep sleep
constexpr uint32_t BAT_AUSENTE_MV          = 2500;   // abaixo disso o divisor nao esta ligado
constexpr uint32_t PERIODO_ENERGIA_MS      = 1000;   // ciclo da task de energia
constexpr uint32_t PERIODO_BATERIA_S       = 60;     // le a bateria a cada 60 s
constexpr uint32_t REPETE_AVISO_S          = 300;    // repete aviso de bateria fraca a cada 5 min
constexpr uint32_t INATIVIDADE_MS          = 60000;  // sem uso por 60 s = deep sleep


// ----------------- DIAGNOSTICO -----------------
constexpr uint32_t PERIODO_DIAGNOSTICO_MS  = 30000;  // verifica perifericos a cada 30 s


// ----------------- AUDIOS (/mp3/000X.mp3) -----------------
// Provisorio: no passo do modulo de audio viram um enum class
constexpr uint8_t AUDIO_2_REAIS     = 1;    // "Essa eh uma nota de 2 reais"
constexpr uint8_t AUDIO_5_REAIS     = 2;    // "Essa eh uma nota de 5 reais"
constexpr uint8_t AUDIO_10_REAIS    = 3;    // "Essa eh uma nota de 10 reais"
constexpr uint8_t AUDIO_20_REAIS    = 4;    // "Essa eh uma nota de 20 reais"
constexpr uint8_t AUDIO_100_REAIS   = 5;    // "Essa eh uma nota de 100 reais"
constexpr uint8_t AUDIO_NAO_IDENT   = 6;    // "Vou te ajudar a identificar qual cedula de dinheiro voce tem"
constexpr uint8_t AUDIO_BOAS_VINDAS = 7;    // "nao consegui identificar"
constexpr uint8_t AUDIO_50_REAIS    = 8;    // "Essa eh uma nota de 50 reaiss"
constexpr uint8_t AUDIO_200_REAIS   = 9;    // "Essa eh uma nota de 200 reais"
constexpr uint8_t AUDIO_SEM_NOTA    = 10;   // "nenhuma nota detectada"
constexpr uint8_t AUDIO_BAT_FRACA   = 11;   // "bateria fraca"
constexpr uint8_t AUDIO_BAT_DESC    = 12;   // "bateria descarregada"


// ----------------- DEPURACAO -----------------
// Continua como #define porque e usado em #if (compilacao condicional)
#define DEBUG_STACK 0    // 1 = mostra a pilha livre de cada task