#include <Arduino.h>
#include "DFRobotDFPlayerMini.h"
#include "hal_audio.h"

// =====================================================
// DFPlayer Mini
// =====================================================
namespace audio {

// ---------------- ESTADO INTERNO ----------------
static DFRobotDFPlayerMini dfPlayer;
static bool inicializado = false;
static volatile bool ok = false;   // atualizado por verificar()

// Codigo da resposta "quantidade de arquivos no cartao"
static constexpr uint8_t RESPOSTA_CONTAGEM = 0x48;

// ---------------- INTERFACE PUBLICA ----------------

bool iniciar(const Config &cfg) {
  Serial2.begin(9600, SERIAL_8N1, cfg.pinoRx, cfg.pinoTx);
  inicializado = dfPlayer.begin(Serial2);
  ok = inicializado;

  if (!inicializado) {
    Serial.println("Erro ao inicializar o DFPlayer (verifique conexoes e cartao SD)");
    return false;
  }
  Serial.println("DFPlayer inicializado.");
  dfPlayer.setTimeOut(cfg.timeoutMs);
  dfPlayer.volume(cfg.volume);
  return true;
}

void tocar(uint8_t faixa) {
  if (inicializado) dfPlayer.playMp3Folder(faixa);
}

bool verificar() {
  bool resposta = false;
  if (inicializado) {
    for (uint8_t tentativa = 0; tentativa < 2 && !resposta; tentativa++) {
      // descarta eventos pendentes do modulo
      for (uint8_t i = 0; i < 16 && dfPlayer.available(); i++) dfPlayer.read();

      int arquivos = dfPlayer.readFileCounts();
      resposta = (arquivos > 0 && dfPlayer.readCommand() == RESPOSTA_CONTAGEM);
      if (!resposta) vTaskDelay(pdMS_TO_TICKS(200));
    }
  }
  ok = resposta;
  return resposta;
}

bool operante() {
  return ok;
}

void dormir() {
  if (inicializado) dfPlayer.sleep();
}

}  // namespace audio

// =====================================================
// Buzzer
// =====================================================
namespace buzzer {

static uint8_t pinoBuzzer = 0;
static bool configurado = false;

// Duracoes dos bipes (ms)
static constexpr uint16_t CURTO_LIGADO  = 120, CURTO_PAUSA  = 180;
static constexpr uint16_t LONGO_LIGADO  = 600, LONGO_PAUSA  = 250;
static constexpr uint16_t ALERTA_LIGADO = 500, ALERTA_PAUSA = 200;

static void bipe(uint16_t ligadoMs, uint16_t pausaMs) {
  if (!configurado) return;
  digitalWrite(pinoBuzzer, HIGH);
  vTaskDelay(pdMS_TO_TICKS(ligadoMs));
  digitalWrite(pinoBuzzer, LOW);
  vTaskDelay(pdMS_TO_TICKS(pausaMs));
}

void iniciar(uint8_t pino) {
  pinoBuzzer = pino;
  pinMode(pinoBuzzer, OUTPUT);
  digitalWrite(pinoBuzzer, LOW);
  configurado = true;
}

void sequencia(uint8_t curtos, uint8_t longos) {
  for (uint8_t i = 0; i < curtos; i++) bipe(CURTO_LIGADO, CURTO_PAUSA);
  for (uint8_t i = 0; i < longos; i++) bipe(LONGO_LIGADO, LONGO_PAUSA);
}

void alerta() {
  for (uint8_t i = 0; i < 3; i++) bipe(ALERTA_LIGADO, ALERTA_PAUSA);
}

void desligar() {
  if (configurado) digitalWrite(pinoBuzzer, LOW);
}

}  // namespace buzzer