#include <Arduino.h>
#include <Preferences.h>
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "hal_energia.h"

namespace energia {

// ---------------- ESTADO INTERNO ----------------
// RTC_DATA_ATTR: fica na memoria RTC, que nao apaga no deep sleep
RTC_DATA_ATTR static bool dormiuPorBateriaRtc = false;

static Config config;
static Preferences prefs;

// Memoria nao volatil: um "espaco de nomes" com duas chaves
static constexpr const char *NVS_ESPACO       = "vcash";
static constexpr const char *NVS_DESLIGAMENTOS = "desl_crit";
static constexpr const char *NVS_ULTIMA_TENSAO = "ultima_mv";

static constexpr uint8_t  N_LEITURAS_ADC  = 16;   // media para reduzir ruido
static constexpr uint32_t PAUSA_ADC_MS    = 2;

// ---------------- INTERFACE PUBLICA ----------------

bool iniciar(const Config &cfg) {
  config = cfg;
  analogSetPinAttenuation(config.pinoBateria, ADC_11db);   // faixa ate ~3,1 V

  bool peloBotao = (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0);
  if (peloBotao) {
    rtc_gpio_deinit((gpio_num_t)config.pinoDespertar);   // devolve o pino ao modo digital
  }
  return peloBotao;
}

bool dormiuPorBateria() {
  return dormiuPorBateriaRtc;
}

uint32_t lerBateriaMv() {
  uint32_t soma = 0;
  for (uint8_t i = 0; i < N_LEITURAS_ADC; i++) {
    soma += analogReadMilliVolts(config.pinoBateria);
    vTaskDelay(pdMS_TO_TICKS(PAUSA_ADC_MS));
  }
  return (uint32_t)((soma / N_LEITURAS_ADC) * config.fatorDivisor);
}

Historico lerHistorico() {
  Historico h;
  prefs.begin(NVS_ESPACO, true);   // true = somente leitura
  h.desligamentosCriticos = prefs.getUInt(NVS_DESLIGAMENTOS, 0);
  h.ultimaTensaoMv        = prefs.getUInt(NVS_ULTIMA_TENSAO, 0);
  prefs.end();
  return h;
}

void registrarDesligamentoCritico(uint32_t tensaoMv) {
  prefs.begin(NVS_ESPACO, false);
  prefs.putUInt(NVS_DESLIGAMENTOS, prefs.getUInt(NVS_DESLIGAMENTOS, 0) + 1);
  prefs.putUInt(NVS_ULTIMA_TENSAO, tensaoMv);
  prefs.end();
}

void dormir(bool porBateria) {
  dormiuPorBateriaRtc = porBateria;

  // botao com pull-up mantido durante o sono; acorda em nivel baixo
  rtc_gpio_pullup_en((gpio_num_t)config.pinoDespertar);
  rtc_gpio_pulldown_dis((gpio_num_t)config.pinoDespertar);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)config.pinoDespertar, 0);
  esp_deep_sleep_start();
}

}  // namespace energia