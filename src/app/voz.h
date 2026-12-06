// ----------------------------------------------------
// Aplicacao: anuncio das mensagens ao usuario
// ----------------------------------------------------

// Decide como avisar o usuario: voz pelo DFPlayer ou, se ele
// falhar, codigo de bipes no buzzer (FOp01).
#pragma once
#include "mensagens.h"

// Anuncia a mensagem. Pode ser chamada por qualquer task.
void tocarMensagem(Mensagem mensagem);
