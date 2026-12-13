// O resumo de 5 minutos para o rádio. Rodar no PC: pio test -e native
#include <math.h>
#include <unity.h>

#include "Resumo.h"

using namespace bemtevi;

void setUp() {}
void tearDown() {}

static void mediaEMaiorRajada() {
  Resumo r;
  r.somar(20, 60, 1010, 100, 2, 5);
  r.somar(22, 62, 1012, 300, 4, 9);
  r.somar(24, NAN, 1014, 200, 3, 7);
  const Resumo::Valores v = r.fechar();
  TEST_ASSERT_EQUAL_UINT16(3, v.leituras);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 22, v.temperatura);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 61, v.umidade);  // a leitura sem umidade não entra na conta
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1012, v.pressao);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 3, v.vento);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 9, v.rajada);
}

static void fecharRecomeca() {
  Resumo r;
  r.somar(20, 60, 1010, 100, 2, 5);
  r.fechar();
  TEST_ASSERT_EQUAL_UINT16(0, r.leituras());
  const Resumo::Valores v = r.fechar();
  TEST_ASSERT_TRUE(isnan(v.temperatura));
  TEST_ASSERT_TRUE(isnan(v.rajada));
}

static void semSensor() {
  Resumo r;
  r.somar(NAN, NAN, NAN, NAN, NAN, NAN);
  const Resumo::Valores v = r.fechar();
  TEST_ASSERT_TRUE(isnan(v.umidade));
  TEST_ASSERT_EQUAL_UINT16(1, v.leituras);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(mediaEMaiorRajada);
  RUN_TEST(fecharRecomeca);
  RUN_TEST(semSensor);
  return UNITY_END();
}
