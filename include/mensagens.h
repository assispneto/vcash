// ----------------------------------------------------
// Mensagens de voz do VCash
// ----------------------------------------------------

// Catalogo do cartao microSD: o valor de cada item e o
// numero do arquivo em /mp3 (ex.: R50 = 8 -> 0008.mp3).
#pragma once
#include <stdint.h>
#include "core_classificador.h"

enum class Mensagem : uint8_t {
  R2                  = 1,
  R5                  = 2,
  R10                 = 3,
  R20                 = 4,
  R100                = 5,
  NaoIdentificada     = 6,
  BoasVindas          = 7,
  R50                 = 8,
  R200                = 9,
  SemNota             = 10,
  BateriaFraca        = 11,
  BateriaDescarregada = 12
};

// Mensagem que anuncia cada resultado da classificacao
inline Mensagem mensagemDaCedula(Cedula cedula) {
  switch (cedula) {
    case Cedula::R2:      return Mensagem::R2;
    case Cedula::R5:      return Mensagem::R5;
    case Cedula::R10:     return Mensagem::R10;
    case Cedula::R20:     return Mensagem::R20;
    case Cedula::R50:     return Mensagem::R50;
    case Cedula::R100:    return Mensagem::R100;
    case Cedula::R200:    return Mensagem::R200;
    case Cedula::Nenhuma: return Mensagem::SemNota;
    default:              return Mensagem::NaoIdentificada;
  }
}