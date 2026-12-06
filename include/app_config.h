// Parametros de comportamento do VCash
// Tempos, limites e ajustes. Os pinos ficam em pinout.h.
#pragma once
#include <stdint.h>

// ----------------- SENSORES -----------------
// 0 = so sensor 1, 1 = so sensor 2, 2 = os dois com media
constexpr uint8_t  MODO_SENSORES           = 2;

constexpr uint16_t LIMITE_PROXIMIDADE      = 150;                       // C abaixo disso = sem nota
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

// ----------------- AUDIO -----------------
constexpr uint8_t  DFPLAYER_VOLUME         = 30;     // 0 a 30
constexpr uint16_t DFPLAYER_TIMEOUT_MS     = 300;    // espera maxima nas consultas ao modulo

// ----------------- TASKS (pilha, prioridade e core) -----------------
constexpr uint32_t STACK_BOTAO             = 2048;   // bytes
constexpr uint32_t STACK_PADRAO            = 4096;   // bytes
constexpr uint8_t  PRIO_BOTAO              = 3;      // maior: trabalho curto e periodico
constexpr uint8_t  PRIO_LEITURA            = 2;
constexpr uint8_t  PRIO_PROCESSA           = 2;
constexpr uint8_t  PRIO_HSB                = 2;
constexpr uint8_t  PRIO_ENERGIA            = 1;      // menor: manutencao
constexpr uint8_t  PRIO_DIAGNOSTICO        = 1;
constexpr uint8_t  CORE_USUARIO            = 1;      // botao, leitura e processamento
constexpr uint8_t  CORE_MANUTENCAO         = 0;      // energia e diagnostico

// ----------------- DEPURACAO -----------------
// Continua como #define porque e usado em #if (compilacao condicional)
#define DEBUG_STACK 0    // 1 = mostra a pilha livre de cada task

// ----------------- VERIFICACOES (tempo de compilacao) -----------------
// Se algum valor acima for alterado para algo invalido,
// o projeto nem compila e a mensagem diz o motivo.
static_assert(MODO_SENSORES <= 2, "MODO_SENSORES deve ser 0, 1 ou 2");
static_assert(N_AMOSTRAS % 2 == 1, "N_AMOSTRAS deve ser impar para a mediana ter um valor central");
static_assert(DEBOUNCE_AMOSTRAS >= 1, "DEBOUNCE_AMOSTRAS deve ser pelo menos 1");
static_assert(BAT_AUSENTE_MV < BAT_CRITICA_MV && BAT_CRITICA_MV < BAT_FRACA_MV,
              "Limites de bateria fora de ordem: AUSENTE < CRITICA < FRACA");
static_assert(PERIODO_ENERGIA_MS >= 1000 && PERIODO_ENERGIA_MS % 1000 == 0,
              "PERIODO_ENERGIA_MS deve ser multiplo de 1000 (a task conta segundos)");
static_assert(INATIVIDADE_MS > PERIODO_ENERGIA_MS, "INATIVIDADE_MS deve ser maior que PERIODO_ENERGIA_MS");
static_assert(DFPLAYER_VOLUME <= 30, "DFPLAYER_VOLUME vai de 0 a 30");
static_assert(CORE_USUARIO <= 1 && CORE_MANUTENCAO <= 1, "O ESP32 so tem os cores 0 e 1");
