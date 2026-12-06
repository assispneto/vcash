#include "voz.h"
#include "console.h"
#include "recursos.h"
#include "hal_audio.h"

// Fallback quando o DFPlayer falha (FOp01)
// Notas: 1 a 7 bipes curtos (2, 5, 10, 20, 50, 100, 200)
// Nao identificada: 1 longo | Sem nota: 2 longos | Bateria: 3 longos
static void bipesFallback(Mensagem mensagem) {
  switch (mensagem) {
    case Mensagem::R2:                  buzzer::sequencia(1, 0); break;
    case Mensagem::R5:                  buzzer::sequencia(2, 0); break;
    case Mensagem::R10:                 buzzer::sequencia(3, 0); break;
    case Mensagem::R20:                 buzzer::sequencia(4, 0); break;
    case Mensagem::R50:                 buzzer::sequencia(5, 0); break;
    case Mensagem::R100:                buzzer::sequencia(6, 0); break;
    case Mensagem::R200:                buzzer::sequencia(7, 0); break;
    case Mensagem::NaoIdentificada:     buzzer::sequencia(0, 1); break;
    case Mensagem::SemNota:             buzzer::sequencia(0, 2); break;
    case Mensagem::BateriaFraca:
    case Mensagem::BateriaDescarregada: buzzer::sequencia(0, 3); break;
    default: break;   // boas-vindas nao tem bipe
  }
}

static bool ehAvisoDeBateria(Mensagem mensagem) {
  return mensagem == Mensagem::BateriaFraca ||
         mensagem == Mensagem::BateriaDescarregada;
}

void tocarMensagem(Mensagem mensagem) {
  {
    Trava trava(xMutexPerifericos);
    if (audio::operante()) audio::tocar(static_cast<uint8_t>(mensagem));
    else                   bipesFallback(mensagem);
  }   // mutex devolvido aqui

  // mede o tempo entre o botao e o comando de audio (RNF03)
  if (!ehAvisoDeBateria(mensagem)) {
    uint32_t dt = consumirTempoDoAperto();
    if (dt > 0) console::printf("Tempo botao -> comando de audio: %u ms", (unsigned)dt);
  }

  registrarAtividade();
}
