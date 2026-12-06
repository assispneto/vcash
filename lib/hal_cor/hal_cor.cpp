#include <Arduino.h>
#include <Wire.h>
#include "Adafruit_TCS34725.h"
#include "hal_cor.h"

namespace cor {

// ---------------- ESTADO INTERNO ----------------
// Os dois sensores usam o endereco 0x29, por isso cada um tem seu barramento
static Adafruit_TCS34725 tcs1(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);
static Adafruit_TCS34725 tcs2(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);

// Contagem maxima com integracao de 50 ms (ATIME = 0xEB)
static constexpr uint32_t CONTAGEM_MAXIMA = 1024UL * (256 - 0xEB);

static Config config;
static bool sensor1Ok = false;
static bool sensor2Ok = false;

// ---------------- FUNCOES INTERNAS ----------------

// Tenta iniciar um sensor ate 3 vezes
static bool iniciarSensor(Adafruit_TCS34725 &sensor, TwoWire &barramento) {
  for (uint8_t t = 0; t < 3; t++) {
    if (sensor.begin(TCS34725_ADDRESS, &barramento)) {
      sensor.disable();   // fica em repouso ate a leitura
      return true;
    }
    delay(200);
  }
  return false;
}

static bool presenteNoBarramento(TwoWire &barramento) {
  barramento.beginTransmission(TCS34725_ADDRESS);
  return barramento.endTransmission() == 0;
}

static bool saturou(uint16_t r, uint16_t g, uint16_t b, uint16_t c) {
  return r >= CONTAGEM_MAXIMA || g >= CONTAGEM_MAXIMA ||
         b >= CONTAGEM_MAXIMA || c >= CONTAGEM_MAXIMA;
}

// ---------------- INTERFACE PUBLICA ----------------

void iniciar(const Config &cfg) {
  config = cfg;
  if (config.nAmostras > MAX_AMOSTRAS) config.nAmostras = MAX_AMOSTRAS;

  Wire.begin(config.sda1, config.scl1);
  Wire1.begin(config.sda2, config.scl2);

  // LEDs comecam apagados
  pinMode(config.led1, OUTPUT);
  analogWrite(config.led1, 0);
  pinMode(config.led2, OUTPUT);
  analogWrite(config.led2, 0);

  if (emUso(1)) {
    sensor1Ok = iniciarSensor(tcs1, Wire);
    Serial.println(sensor1Ok ? "Sensor 1 (Wire) inicializado." : "Erro: sensor 1 nao encontrado!");
  }
  if (emUso(2)) {
    sensor2Ok = iniciarSensor(tcs2, Wire1);
    Serial.println(sensor2Ok ? "Sensor 2 (Wire1) inicializado." : "Erro: sensor 2 nao encontrado!");
  }
  if (!disponivel()) {
    Serial.println("Erro: nenhum TCS34725 disponivel! Verifique as ligacoes.");
  }
}

bool disponivel() {
  return sensor1Ok || sensor2Ok;
}

bool emUso(uint8_t sensor) {
  if (sensor == 1) return config.modo == 0 || config.modo == 2;
  if (sensor == 2) return config.modo == 1 || config.modo == 2;
  return false;
}

bool responde(uint8_t sensor) {
  if (sensor == 1) return sensor1Ok && presenteNoBarramento(Wire);
  if (sensor == 2) return sensor2Ok && presenteNoBarramento(Wire1);
  return false;
}

void adquirir(Amostras &saida) {
  uint16_t r, g, b, c;
  saida.n = 0;
  saida.saturado = false;
  if (!disponivel()) return;

  // 1. Acende os LEDs dos sensores em uso
  if (sensor1Ok) analogWrite(config.led1, config.dutyLed1);
  if (sensor2Ok) analogWrite(config.led2, config.dutyLed2);

  // 2. Espera a luz estabilizar
  vTaskDelay(pdMS_TO_TICKS(config.estabilizacaoMs));

  // 3. Ativa os sensores e descarta a primeira leitura
  if (sensor1Ok) tcs1.enable();
  if (sensor2Ok) tcs2.enable();
  if (sensor1Ok) tcs1.getRawData(&r, &g, &b, &c);
  if (sensor2Ok) tcs2.getRawData(&r, &g, &b, &c);

  // 4. Amostras: media entre os sensores em cada uma
  for (uint8_t i = 0; i < config.nAmostras; i++) {
    uint32_t somaR = 0, somaG = 0, somaB = 0, somaC = 0;
    uint8_t  nSensores = 0;

    if (sensor1Ok) {
      tcs1.getRawData(&r, &g, &b, &c);
      if (saturou(r, g, b, c)) saida.saturado = true;
      somaR += r; somaG += g; somaB += b; somaC += c;
      nSensores++;
    }
    if (sensor2Ok) {
      tcs2.getRawData(&r, &g, &b, &c);
      if (saturou(r, g, b, c)) saida.saturado = true;
      somaR += r; somaG += g; somaB += b; somaC += c;
      nSensores++;
    }

    saida.r[i] = somaR / nSensores;
    saida.g[i] = somaG / nSensores;
    saida.b[i] = somaB / nSensores;
    saida.c[i] = somaC / nSensores;
    saida.n++;

    if (config.esperaExtraMs > 0) vTaskDelay(pdMS_TO_TICKS(config.esperaExtraMs));
  }

  // 5. Sensores em repouso e LEDs apagados
  desligar();
}

void desligar() {
  if (sensor1Ok) tcs1.disable();
  if (sensor2Ok) tcs2.disable();
  analogWrite(config.led1, 0);
  analogWrite(config.led2, 0);
}

}  // namespace cor