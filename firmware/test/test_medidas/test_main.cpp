// Testes das contas do Bem-te-vi:  pio test -e native
#include <unity.h>

#include "Medidas.h"
#include "Raio.h"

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

static void test_vento_loop_atrasado_divide_os_pulsos() {
  JanelaVento j;
  j.tick(0, 0);
  for (int s = 1; s <= 20; s++) j.tick(s * 2, s * 1000);  // 2 pulsos por segundo
  j.tick(40 + 100, 60000);  // o loop travou 40 s: os 100 pulsos são divididos pelos 40 segundos
  TEST_ASSERT_FLOAT_WITHIN(0.01f, (40 + 100) / 60.0f, j.mediaMs(1.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 2.5f, j.rajadaMs(1.0f));  // e não 100 pulsos num segundo só
}

static void test_vento_loop_parado_mais_que_a_janela() {
  JanelaVento j;
  j.tick(0, 0);
  j.tick(3600, 1800UL * 1000UL);  // 30 min parado, 2 pulsos por segundo
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f, j.mediaMs(1.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f, j.rajadaMs(1.0f));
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


static void test_raio_distancia_e_energia() {
  TEST_ASSERT_EQUAL_UINT8(1, kmDoAs3935(0x01));    // em cima
  TEST_ASSERT_EQUAL_UINT8(40, kmDoAs3935(0x28));
  TEST_ASSERT_EQUAL_UINT8(17, kmDoAs3935(0xC0 | 17));  // bits 7 e 6 não contam
  TEST_ASSERT_EQUAL_UINT8(0, kmDoAs3935(0x3F));    // fora do alcance
  TEST_ASSERT_EQUAL_UINT8(0, kmDoAs3935(7));       // não é um degrau do chip
  TEST_ASSERT_EQUAL_UINT32(0x1A2B3C, energiaDoAs3935(0x3C, 0x2B, 0xFA));  // só 5 bits do 0x06
}

static void test_raio_recentes() {
  RaiosRecentes r;
  TEST_ASSERT_EQUAL_UINT8(0, r.maisPertoKm(1000));
  TEST_ASSERT_TRUE(r.tendencia(1000) == Tendencia::SemDados);
  // Tempestade chegando: 31, 27, 24, 20, 17, 14 km a cada 2 min
  const uint8_t km[] = {31, 27, 24, 20, 17, 14};
  for (int i = 0; i < 6; i++) r.registrar(10000 + i * 120, km[i]);
  TEST_ASSERT_EQUAL_UINT8(14, r.maisPertoKm(10700));
  TEST_ASSERT_EQUAL_UINT16(6, r.naUltimaHora(10700));
  TEST_ASSERT_TRUE(r.tendencia(10700) == Tendencia::Aproximando);
  TEST_ASSERT_EQUAL_STRING("aproximando", textoTendencia(r.tendencia(10700)));
  // Uma hora depois não conta mais
  TEST_ASSERT_EQUAL_UINT8(0, r.maisPertoKm(10700 + 3600));
  TEST_ASSERT_EQUAL_UINT16(0, r.naUltimaHora(10700 + 3700));
  // Indo embora
  RaiosRecentes s;
  for (int i = 0; i < 6; i++) s.registrar(10000 + i * 120, km[5 - i]);
  TEST_ASSERT_TRUE(s.tendencia(10700) == Tendencia::Afastando);
  // Parada no mesmo lugar
  RaiosRecentes p;
  for (int i = 0; i < 6; i++) p.registrar(10000 + i * 120, i % 2 ? 12 : 10);
  TEST_ASSERT_TRUE(p.tendencia(10700) == Tendencia::Parada);
  // Muitos raios: guarda só os últimos MAXIMO
  RaiosRecentes m;
  for (uint32_t i = 0; i < 100; i++) m.registrar(20000 + i, 20);
  TEST_ASSERT_EQUAL_UINT16(RaiosRecentes::MAXIMO, m.naUltimaHora(20100));
  TEST_ASSERT_EQUAL_UINT32(20099, m.ultimoTempo());
}

static void test_raio_do_dia_e_linha() {
  RaiosDoDia d;
  d.somar(20); d.somar(8); d.somar(31);
  TEST_ASSERT_EQUAL_UINT16(3, d.quantos);
  TEST_ASSERT_EQUAL_UINT8(8, d.menorKm);
  char linha[40];
  formatarLinhaRaio(linha, sizeof(linha), 17 * 60 + 5, 12, 123456);
  TEST_ASSERT_EQUAL_STRING("D;17:05;12;123456", linha);
  uint16_t minuto; uint8_t km; uint32_t energia;
  TEST_ASSERT_TRUE(lerLinhaRaio(linha, minuto, km, energia));
  TEST_ASSERT_EQUAL_UINT16(17 * 60 + 5, minuto);
  TEST_ASSERT_EQUAL_UINT8(12, km);
  TEST_ASSERT_EQUAL_UINT32(123456, energia);
  TEST_ASSERT_TRUE(lerLinhaRaio("D;00:00;1", minuto, km, energia));  // sem energia
  TEST_ASSERT_EQUAL_UINT32(0, energia);
  TEST_ASSERT_FALSE(lerLinhaRaio("T;17:05;12;1", minuto, km, energia));
  TEST_ASSERT_FALSE(lerLinhaRaio("D;25:00;12;1", minuto, km, energia));
  TEST_ASSERT_FALSE(lerLinhaRaio("D;10:00;0;1", minuto, km, energia));
  TEST_ASSERT_FALSE(lerLinhaRaio("D;10:00;x", minuto, km, energia));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_chuva_e_vento);
  RUN_TEST(test_rumo);
  RUN_TEST(test_chuva_zera_no_dia_seguinte);
  RUN_TEST(test_serie_circular);
  RUN_TEST(test_vento_media_e_rajada);
  RUN_TEST(test_vento_loop_atrasado_divide_os_pulsos);
  RUN_TEST(test_vento_loop_parado_mais_que_a_janela);
  RUN_TEST(test_filtro_descarta_salto);
  RUN_TEST(test_calibracao_e_luz);
  RUN_TEST(test_raio_distancia_e_energia);
  RUN_TEST(test_raio_recentes);
  RUN_TEST(test_raio_do_dia_e_linha);
  return UNITY_END();
}
