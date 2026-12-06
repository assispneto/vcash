// ----------------------------------------------------
// Camada CORE: classificacao das cedulas pela cor
// ----------------------------------------------------

// Nao depende do Arduino: pode ser testado no PC.
#pragma once
#include <stdint.h>

// Resultado possivel da classificacao
enum class Cedula : uint8_t {
  Nenhuma,          // fenda vazia ou luz insuficiente
  NaoIdentificada,  // cor fora de todas as faixas
  R2,
  R5,
  R10,
  R20,
  R50,
  R100,
  R200
};

// Cor no espaco HSV
struct CorHsv {
  float h;   // matiz, 0 a 360 graus
  float s;   // saturacao, 0 a 1
  float v;   // valor, 0 a 1
};

// Converte R, G, B (normalizados pelo canal C) para HSV.
// Com c = 0 retorna tudo zero.
CorHsv rgbParaHsv(uint16_t r, uint16_t g, uint16_t b, uint16_t c);

// Compara a cor com a base de calibracao e devolve a cedula.
Cedula classificar(const CorHsv &cor, uint16_t c);

// Nome da cedula para o monitor serial (ex.: "R$ 20,00")
const char *nomeCedula(Cedula cedula);