#include <math.h>
#include "core_classificador.h"

// ---------------- BASE DE CALIBRACAO ----------------
// Faixas levantadas com 50 insercoes de cada cedula.
// A ordem importa: a primeira faixa atendida define o resultado.
// Para calibrar uma nova cedula, basta acrescentar uma linha.

struct FaixaCalibracao {
  Cedula   cedula;
  float    hMin, hMax;   // matiz (graus)
  float    sMin, sMax;   // saturacao
  uint16_t cMin, cMax;   // canal C (luz total)
};

static constexpr uint16_t C_LIVRE = 0xFFFF;   // sem limite superior de C
static constexpr uint16_t C_MINIMO = 45;      // abaixo disso nao ha cedula

static const FaixaCalibracao TABELA[] = {
  //  cedula         hMin    hMax    sMin  sMax   cMin  cMax
  { Cedula::R20,   130.0f, 158.0f, 0.18f, 0.40f,    0, C_LIVRE },
  { Cedula::R50,   160.0f, 174.0f, 0.25f, 0.50f,    0, C_LIVRE },
  { Cedula::R10,   178.0f, 191.0f, 0.30f, 0.48f,    0, C_LIVRE },
  { Cedula::R5,    194.0f, 202.0f, 0.39f, 0.49f,  110, C_LIVRE },
  { Cedula::R5,    186.0f, 194.0f, 0.50f, 0.70f,    0, 100     },
  { Cedula::R2,    194.5f, 202.0f, 0.50f, 0.65f,   60, 112     },
  { Cedula::R100,  188.0f, 197.0f, 0.50f, 0.70f,  120, C_LIVRE },
  // R$ 200,00: falta calibrar
};

static constexpr uint8_t N_FAIXAS = sizeof(TABELA) / sizeof(TABELA[0]);

// ---------------- FUNCOES ----------------

static float maior(float a, float b) { return a > b ? a : b; }
static float menor(float a, float b) { return a < b ? a : b; }

CorHsv rgbParaHsv(uint16_t r, uint16_t g, uint16_t b, uint16_t c) {
  CorHsv cor = {0.0f, 0.0f, 0.0f};
  if (c == 0) return cor;

  // normaliza pela luz total para reduzir o efeito do brilho
  float R = (float)r / c;
  float G = (float)g / c;
  float B = (float)b / c;

  float maxVal = maior(R, maior(G, B));
  float minVal = menor(R, menor(G, B));
  float delta  = maxVal - minVal;

  cor.v = maxVal;
  cor.s = (maxVal == 0.0f) ? 0.0f : delta / maxVal;

  if (delta == 0.0f)      cor.h = 0.0f;
  else if (maxVal == R)   cor.h = 60.0f * fmodf((G - B) / delta, 6.0f);
  else if (maxVal == G)   cor.h = 60.0f * (((B - R) / delta) + 2.0f);
  else                    cor.h = 60.0f * (((R - G) / delta) + 4.0f);

  if (cor.h < 0.0f) cor.h += 360.0f;
  return cor;
}

static bool dentro(float x, float minimo, float maximo) {
  return x >= minimo && x <= maximo;
}

Cedula classificar(const CorHsv &cor, uint16_t c) {
  if (c < C_MINIMO) return Cedula::Nenhuma;

  for (uint8_t i = 0; i < N_FAIXAS; i++) {
    const FaixaCalibracao &f = TABELA[i];
    if (dentro(cor.h, f.hMin, f.hMax) &&
        dentro(cor.s, f.sMin, f.sMax) &&
        c >= f.cMin && c <= f.cMax) {
      return f.cedula;
    }
  }
  return Cedula::NaoIdentificada;
}

const char *nomeCedula(Cedula cedula) {
  switch (cedula) {
    case Cedula::R2:    return "R$ 2,00";
    case Cedula::R5:    return "R$ 5,00";
    case Cedula::R10:   return "R$ 10,00";
    case Cedula::R20:   return "R$ 20,00";
    case Cedula::R50:   return "R$ 50,00";
    case Cedula::R100:  return "R$ 100,00";
    case Cedula::R200:  return "R$ 200,00";
    case Cedula::Nenhuma: return "Nenhuma Nota";
    default:            return "Nao identificada";
  }
}