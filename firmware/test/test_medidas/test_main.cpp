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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_chuva_e_vento);
  RUN_TEST(test_rumo);
  RUN_TEST(test_chuva_zera_no_dia_seguinte);
  RUN_TEST(test_serie_circular);
  return UNITY_END();
}
