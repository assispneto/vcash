// ----------------------------------------------------
// Aplicacao: console (monitor serial seguro entre tasks)
// ----------------------------------------------------

// Todas as mensagens passam por aqui. O mutex do serial fica
// escondido dentro do modulo: quem escreve nunca precisa pegar
// nem devolver o mutex.
#pragma once
#include <stdint.h>

namespace console {

// Inicia o serial e cria o mutex. Chamar primeiro no setup.
void iniciar(uint32_t velocidade);

// Escreve uma linha
void println(const char *texto);

// Escreve com formatacao (igual ao printf) e pula linha
void printf(const char *formato, ...) __attribute__((format(printf, 1, 2)));

// Mensagem padrao de fim de leitura
void aguardando();

// Pilha livre da task atual (so com DEBUG_STACK = 1)
void pilha(const char *nomeTask);

// Espera o envio de tudo o que esta no buffer (antes do deep sleep)
void esvaziar();

}  // namespace console
