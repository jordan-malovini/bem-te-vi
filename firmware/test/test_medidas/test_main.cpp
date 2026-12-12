// Testes das contas do Bem-te-vi:  pio test -e native
#include <unity.h>

#include "Medidas.h"

using namespace bemtevi;

void setUp() {}
void tearDown() {}

static void test_chuva_e_vento() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.2f, chuvaMm(16));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.667f, ventoMs(10, 10000));  // 1 volta por segundo
  TEST_ASSERT_EQUAL_FLOAT(0.0f, ventoMs(10, 0));
}

static void test_rumo() {
  TEST_ASSERT_EQUAL_UINT8(0, rumo(0));
  TEST_ASSERT_EQUAL_UINT8(0, rumo(350));
  TEST_ASSERT_EQUAL_UINT8(2, rumo(90));   // L
  TEST_ASSERT_EQUAL_UINT8(3, rumo(120));  // SE
  TEST_ASSERT_EQUAL_UINT8(6, rumo(-90));  // O
}

static void test_chuva_zera_no_dia_seguinte() {
  ChuvaDoDia c;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, c.atualizar(100, 20000));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, c.atualizar(105, 20000));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, c.atualizar(105, 20001));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.4f, c.atualizar(107, 20001));
}

static void test_serie_circular() {
  Serie<3> s;
  s.guardar(1, 10);
  s.guardar(2, 20);
  s.guardar(3, 30);
  s.guardar(4, 40);
  TEST_ASSERT_EQUAL_UINT32(3, s.quantos());
  uint32_t t;
  int16_t v;
  s.ponto(0, t, v);
  TEST_ASSERT_EQUAL_UINT32(2, t);
  TEST_ASSERT_EQUAL_INT16(20, v);
  s.ponto(2, t, v);
  TEST_ASSERT_EQUAL_UINT32(4, t);
}

static void test_vento_media_e_rajada() {
  JanelaVento j;
  uint32_t pulsos = 0, t = 0;
  j.tick(pulsos, t);
  TEST_ASSERT_TRUE(isnan(j.mediaMs(0.667f)));
  // 60 s com 1 pulso por segundo e uma rajada de 3 s com 6 pulsos por segundo
  for (int s = 1; s <= 60; s++) {
    pulsos += (s >= 30 && s < 33) ? 6 : 1;
    t += 1000;
    j.tick(pulsos, t);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.01f, (57 + 18) / 60.0f * 0.667f, j.mediaMs(0.667f));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 6 * 0.667f, j.rajadaMs(0.667f));
}

static void test_vento_loop_atrasado_nao_inventa_segundos() {
  JanelaVento j;
  j.tick(0, 0);
  for (int s = 1; s <= 20; s++) j.tick(s * 2, s * 1000);  // 2 pulsos por segundo
  j.tick(40 + 100, 60000);  // o loop travou 40 s: entra um segundo só, não 40
  TEST_ASSERT_TRUE(j.rajadaMs(1.0f) >= 2.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, (40 + 100) / 21.0f, j.mediaMs(1.0f));
}

static void test_filtro_descarta_salto() {
  FiltroSalto f(1.5f, 1.5f);
  TEST_ASSERT_EQUAL_FLOAT(25.0f, f.filtrar(25.0f, 0));
  TEST_ASSERT_TRUE(isnan(f.filtrar(60.0f, 10000)));   // salto impossível em 10 s
  TEST_ASSERT_EQUAL_FLOAT(25.5f, f.filtrar(25.5f, 20000));
  // O mesmo valor novo três vezes seguidas passa a valer
  f.filtrar(35.0f, 30000);
  f.filtrar(35.0f, 40000);
  TEST_ASSERT_EQUAL_FLOAT(35.0f, f.filtrar(35.0f, 50000));
}

static void test_calibracao_e_luz() {
  Calibracao c;
  TEST_ASSERT_NULL(validarCalibracao(c));
  c.mmPorBasculada = 0;
  TEST_ASSERT_NOT_NULL(validarCalibracao(c));
  c = Calibracao{};
  c.ajusteTempC = NAN;
  TEST_ASSERT_NOT_NULL(validarCalibracao(c));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1843.2f, luxDoVeml7700(1000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_chuva_e_vento);
  RUN_TEST(test_rumo);
  RUN_TEST(test_chuva_zera_no_dia_seguinte);
  RUN_TEST(test_serie_circular);
  RUN_TEST(test_vento_media_e_rajada);
  RUN_TEST(test_vento_loop_atrasado_nao_inventa_segundos);
  RUN_TEST(test_filtro_descarta_salto);
  RUN_TEST(test_calibracao_e_luz);
  return UNITY_END();
}
