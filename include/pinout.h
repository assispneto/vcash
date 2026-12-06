// -----------------------------------------------------
// Mapa de pinos (ESP32-WROOM-32)
// -----------------------------------------------------

// Mudou a placa ou a ligacao? Altere somente este arquivo.
#pragma once
#include <stdint.h>

// Sensor de cor 1 -> barramento I2C 0 (Wire)
constexpr uint8_t SDA_PIN  = 21;
constexpr uint8_t SCL_PIN  = 22;

// Sensor de cor 2 -> barramento I2C 1 (Wire1)
constexpr uint8_t SDA2_PIN = 25;
constexpr uint8_t SCL2_PIN = 26;

// Iluminacao (PWM)
constexpr uint8_t LED_PIN  = 4;    // led do sensor 1
constexpr uint8_t LED2_PIN = 27;   // led do sensor 2

// Interface com o usuario
constexpr uint8_t BOTAO_PIN  = 33;  // precisa ser pino RTC para acordar do deep sleep
constexpr uint8_t BUZZER_PIN = 13;

// Energia
constexpr uint8_t BAT_PIN = 34;     // ADC1, ligado ao divisor de tensao

// DFPlayer Mini (Serial2)
constexpr uint8_t DFPLAYER_RX_PIN = 16;
constexpr uint8_t DFPLAYER_TX_PIN = 17;