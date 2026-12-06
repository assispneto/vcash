// ----------------------------------------------------
// Camada CORE: funcoes estatisticas
// ----------------------------------------------------

// Nao depende do Arduino: pode ser testado no PC.
#pragma once
#include <stdint.h>

// Retorna a mediana dos n valores.
// Atencao: reordena o vetor recebido.
// Retorna 0 se n for 0.
uint16_t mediana(uint16_t *valores, uint8_t n);