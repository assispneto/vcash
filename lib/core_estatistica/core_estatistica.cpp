#include "core_estatistica.h"

// Insertion sort: simples e eficiente para vetores pequenos (7 amostras)
uint16_t mediana(uint16_t *valores, uint8_t n) {
  if (valores == nullptr || n == 0) return 0;

  for (uint8_t i = 1; i < n; i++) {
    uint16_t chave = valores[i];
    int16_t j = (int16_t)i - 1;
    while (j >= 0 && valores[j] > chave) {
      valores[j + 1] = valores[j];
      j--;
    }
    valores[j + 1] = chave;
  }
  return valores[n / 2];
}