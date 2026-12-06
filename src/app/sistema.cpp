#include <Arduino.h>
#include "pinout.h"
#include "app_config.h"
#include "hal_cor.h"
#include "hal_audio.h"
#include "hal_energia.h"
#include "console.h"
#include "recursos.h"
#include "sistema.h"

// Verificacao que depende de dois modulos: config e hal_cor
static_assert(N_AMOSTRAS <= cor::MAX_AMOSTRAS, "N_AMOSTRAS maior que o vetor do hal_cor (MAX_AMOSTRAS)");

bool iniciarHardware() {
  // Energia primeiro: trata o despertar antes de usar o pino do botao
  energia::Config cfgEnergia;
  cfgEnergia.pinoBateria = BAT_PIN;
  cfgEnergia.fatorDivisor = FATOR_DIVISOR;
  cfgEnergia.pinoDespertar = BOTAO_PIN;
  bool acordouPeloBotao = energia::iniciar(cfgEnergia);

  if (acordouPeloBotao) {
    console::println(energia::dormiuPorBateria() ? "Acordou pelo botao (estava sem bateria)."
                                                 : "Acordou pelo botao.");
  }

  energia::Historico historico = energia::lerHistorico();
  console::printf("Desligamentos por bateria critica: %u (ultima tensao: %u mV)",
                  (unsigned)historico.desligamentosCriticos,
                  (unsigned)historico.ultimaTensaoMv);

  // Botao: pull-up interno, pressionado = nivel baixo
  pinMode(BOTAO_PIN, INPUT_PULLUP);

  // Sensores de cor e LEDs
  cor::Config cfgCor;
  cfgCor.sda1 = SDA_PIN;   cfgCor.scl1 = SCL_PIN;
  cfgCor.sda2 = SDA2_PIN;  cfgCor.scl2 = SCL2_PIN;
  cfgCor.led1 = LED_PIN;   cfgCor.led2 = LED2_PIN;
  cfgCor.dutyLed1 = LED_DUTY;
  cfgCor.dutyLed2 = LED2_DUTY;
  cfgCor.modo = MODO_SENSORES;
  cfgCor.nAmostras = N_AMOSTRAS;
  cfgCor.estabilizacaoMs = ESTABILIZACAO_LED_MS;
  cfgCor.esperaExtraMs = ESPERA_EXTRA_AMOSTRA_MS;
  cor::iniciar(cfgCor);

  // Saida sonora
  audio::Config cfgAudio;
  cfgAudio.pinoRx = DFPLAYER_RX_PIN;
  cfgAudio.pinoTx = DFPLAYER_TX_PIN;
  cfgAudio.volume = DFPLAYER_VOLUME;
  cfgAudio.timeoutMs = DFPLAYER_TIMEOUT_MS;
  audio::iniciar(cfgAudio);
  buzzer::iniciar(BUZZER_PIN);

  return acordouPeloBotao;
}

void entrarDeepSleep(bool porBateria) {
  // pega o mutex e nao devolve: garante que nenhuma leitura ou
  // audio esteja em andamento. Ao acordar, o ESP32 reinicia.
  xSemaphoreTake(xMutexPerifericos, portMAX_DELAY);

  cor::desligar();
  audio::dormir();      // DFPlayer em modo de baixo consumo
  buzzer::desligar();

  console::println(porBateria ? "Bateria critica: entrando em deep sleep."
                              : "Inatividade: entrando em deep sleep.");
  console::esvaziar();

  energia::dormir(porBateria);
}
