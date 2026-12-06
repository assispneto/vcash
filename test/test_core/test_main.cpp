// Testes unitarios da camada CORE (rodam no PC ou na placa)
#include <unity.h>
#include "core_estatistica.h"
#include "core_classificador.h"

void setUp() {}
void tearDown() {}

// ---------------- mediana ----------------
void test_mediana_vetor_impar() {
  uint16_t v[] = {50, 10, 40, 20, 30, 70, 60};
  TEST_ASSERT_EQUAL_UINT16(40, mediana(v, 7));
}

void test_mediana_ignora_valor_isolado() {
  // um pico (ruido) nao altera a mediana
  uint16_t v[] = {100, 101, 99, 5000, 100, 98, 102};
  TEST_ASSERT_EQUAL_UINT16(100, mediana(v, 7));
}

void test_mediana_vetor_vazio() {
  uint16_t v[] = {1};
  TEST_ASSERT_EQUAL_UINT16(0, mediana(v, 0));
}

// ---------------- rgbParaHsv ----------------
void test_hsv_vermelho_puro() {
  CorHsv c = rgbParaHsv(100, 0, 0, 100);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, c.h);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f, c.s);
}

void test_hsv_verde_puro() {
  CorHsv c = rgbParaHsv(0, 100, 0, 100);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 120.0f, c.h);
}

void test_hsv_cinza_sem_saturacao() {
  CorHsv c = rgbParaHsv(50, 50, 50, 100);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, c.s);
}

void test_hsv_c_zero_nao_divide_por_zero() {
  CorHsv c = rgbParaHsv(10, 20, 30, 0);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, c.h);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, c.v);
}

// ---------------- classificar ----------------
static Cedula cl(float h, float s, uint16_t c) {
  CorHsv cor = {h, s, 0.5f};
  return classificar(cor, c);
}

void test_classifica_cada_cedula() {
  TEST_ASSERT_EQUAL(Cedula::R20,  cl(145.0f, 0.30f, 200));
  TEST_ASSERT_EQUAL(Cedula::R50,  cl(167.0f, 0.40f, 200));
  TEST_ASSERT_EQUAL(Cedula::R10,  cl(185.0f, 0.40f, 200));
  TEST_ASSERT_EQUAL(Cedula::R5,   cl(198.0f, 0.45f, 150));
  TEST_ASSERT_EQUAL(Cedula::R5,   cl(190.0f, 0.60f,  90));
  TEST_ASSERT_EQUAL(Cedula::R2,   cl(198.0f, 0.55f,  80));
  TEST_ASSERT_EQUAL(Cedula::R100, cl(192.0f, 0.60f, 150));
}

void test_canal_c_separa_cedulas_de_mesma_cor() {
  // mesma cor, so muda a luz total
  TEST_ASSERT_EQUAL(Cedula::R5,   cl(190.0f, 0.60f,  90));
  TEST_ASSERT_EQUAL(Cedula::R100, cl(190.0f, 0.60f, 150));
}

void test_pouca_luz_e_nenhuma_cedula() {
  TEST_ASSERT_EQUAL(Cedula::Nenhuma, cl(145.0f, 0.30f, 44));
}

void test_cor_fora_das_faixas() {
  TEST_ASSERT_EQUAL(Cedula::NaoIdentificada, cl(30.0f, 0.90f, 200));
}

void test_nomes_das_cedulas() {
  TEST_ASSERT_EQUAL_STRING("R$ 20,00", nomeCedula(Cedula::R20));
  TEST_ASSERT_EQUAL_STRING("Nao identificada", nomeCedula(Cedula::NaoIdentificada));
}

int runTests() {
  UNITY_BEGIN();
  RUN_TEST(test_mediana_vetor_impar);
  RUN_TEST(test_mediana_ignora_valor_isolado);
  RUN_TEST(test_mediana_vetor_vazio);
  RUN_TEST(test_hsv_vermelho_puro);
  RUN_TEST(test_hsv_verde_puro);
  RUN_TEST(test_hsv_cinza_sem_saturacao);
  RUN_TEST(test_hsv_c_zero_nao_divide_por_zero);
  RUN_TEST(test_classifica_cada_cedula);
  RUN_TEST(test_canal_c_separa_cedulas_de_mesma_cor);
  RUN_TEST(test_pouca_luz_e_nenhuma_cedula);
  RUN_TEST(test_cor_fora_das_faixas);
  RUN_TEST(test_nomes_das_cedulas);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000);   // espera o monitor serial
  runTests();
}
void loop() {}
#else
int main() { return runTests(); }
#endif