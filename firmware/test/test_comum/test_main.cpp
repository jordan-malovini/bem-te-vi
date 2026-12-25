// Testes da lógica comum (comum/firmware/ComumLogica), no computador:
//   pio test -e native
#include <string.h>
#include <unity.h>

#include "ConfigBase.h"
#include "MarcaFirmware.h"
#include "Mensagem.h"
#include "Texto.h"

using namespace comum;

void setUp() {}
void tearDown() {}

static void test_solo_ida_e_volta() {
  uint8_t m[TAMANHO_MENSAGEM];
  montarSolo(m, Cabecalho{TipoMensagem::Solo, 0x1234, 7, 90}, DadosSolo{584, SEM_VALOR, 3950, 1, 0b010});
  // bytes iguais aos da proposta do João-de-Barro
  TEST_ASSERT_EQUAL_UINT8(1, m[0]);
  TEST_ASSERT_EQUAL_UINT8(1, m[1]);
  TEST_ASSERT_EQUAL_UINT8(0x34, m[2]);
  TEST_ASSERT_EQUAL_UINT8(0x12, m[3]);
  Cabecalho c;
  TEST_ASSERT_TRUE(lerCabecalho(m, sizeof(m), c));
  TEST_ASSERT_EQUAL(TipoMensagem::Solo, c.tipo);
  TEST_ASSERT_EQUAL_UINT16(0x1234, c.id);
  TEST_ASSERT_EQUAL_UINT16(7, c.numero);
  TEST_ASSERT_EQUAL_UINT16(90, c.idade_s);
  const DadosSolo d = lerSolo(m);
  TEST_ASSERT_EQUAL_UINT16(584, d.umidade1_x10);
  TEST_ASSERT_EQUAL_UINT16(SEM_VALOR, d.umidade2_x10);
  TEST_ASSERT_EQUAL_UINT16(3950, d.bateria_mV);
  TEST_ASSERT_EQUAL_UINT8(1, d.estado);
  TEST_ASSERT_EQUAL_UINT8(2, d.avisos);
}

static void test_clima_temperatura_negativa() {
  uint8_t m[TAMANHO_MENSAGEM];
  montarClima(m, Cabecalho{TipoMensagem::Clima, 2, 1, 0}, DadosClima{-35, 951, 10123, 32});
  const DadosClima d = lerClima(m);
  TEST_ASSERT_EQUAL_INT16(-35, d.temperatura_x10);
  TEST_ASSERT_EQUAL_UINT16(951, d.umidade_x10);
  TEST_ASSERT_EQUAL_UINT16(10123, d.pressao_x10);
  TEST_ASSERT_EQUAL_UINT16(32, d.chuva_x10);
}

static void test_vento_e_rega() {
  uint8_t m[TAMANHO_MENSAGEM];
  montarVento(m, Cabecalho{TipoMensagem::Vento, 2, 2, 0}, DadosVento{25, 61, 120, 14, 3});
  const DadosVento v = lerVento(m);
  TEST_ASSERT_EQUAL_UINT16(61, v.rajada_x10);
  TEST_ASSERT_EQUAL_UINT8(14, v.raio_km);
  montarRega(m, Cabecalho{TipoMensagem::Rega, 3, 9, 0}, DadosRega{2, 1, 840, 0b100, 0});
  const DadosRega r = lerRega(m);
  TEST_ASSERT_EQUAL_UINT8(2, r.setor);
  TEST_ASSERT_EQUAL_UINT16(840, r.restante_s);
  TEST_ASSERT_EQUAL_UINT16(4, r.fila);
}

static void test_ordem() {
  uint8_t m[TAMANHO_MENSAGEM];
  Cabecalho c{TipoMensagem::Ordem, 0, 7, 0};
  DadosOrdem d{};
  d.para = 3;
  d.pedido = Pedido::Ligar;
  d.prazo_min = 2;
  d.valor1 = 4;
  d.valor2 = 15;
  montarOrdem(m, c, d);
  Cabecalho lido;
  TEST_ASSERT_TRUE(lerCabecalho(m, sizeof(m), lido));
  TEST_ASSERT_EQUAL(TipoMensagem::Ordem, lido.tipo);
  const DadosOrdem o = lerOrdem(m);
  TEST_ASSERT_EQUAL_UINT16(3, o.para);
  TEST_ASSERT_EQUAL(Pedido::Ligar, o.pedido);
  TEST_ASSERT_EQUAL_UINT8(4, o.valor1);
  TEST_ASSERT_EQUAL_UINT16(15, o.valor2);
  TEST_ASSERT_TRUE(ordemValeParaMim(lido, o, 3));
  TEST_ASSERT_FALSE(ordemValeParaMim(lido, o, 4));  // era para outro
  lido.idade_s = 121;
  TEST_ASSERT_FALSE(ordemValeParaMim(lido, o, 3));  // passou do prazo
  // Hora: 32 bits
  DadosOrdem h{};
  h.para = PARA_TODOS;
  h.pedido = Pedido::Hora;
  h.hora = 1800000123u;
  montarOrdem(m, c, h);
  TEST_ASSERT_EQUAL_UINT32(1800000123u, lerOrdem(m).hora);
  TEST_ASSERT_TRUE(ordemValeParaMim(c, lerOrdem(m), 99));
  // Ler às: a hora também em 32 bits
  DadosOrdem la{};
  la.para = 7;
  la.pedido = Pedido::LerAs;
  la.hora = 1800003600u;
  montarOrdem(m, c, la);
  TEST_ASSERT_TRUE(lerOrdem(m).pedido == Pedido::LerAs);
  TEST_ASSERT_EQUAL_UINT32(1800003600u, lerOrdem(m).hora);
}

static void test_mensagem_errada() {
  uint8_t m[TAMANHO_MENSAGEM] = {0};
  Cabecalho c;
  TEST_ASSERT_FALSE(lerCabecalho(m, sizeof(m), c));  // versão 0
  m[0] = VERSAO_MENSAGEM;
  TEST_ASSERT_FALSE(lerCabecalho(m, 15, c));         // curta
  TEST_ASSERT_TRUE(lerCabecalho(m, 16, c));
}

static void test_token() {
  TEST_ASSERT_TRUE(tokenIgual("abc123", "abc123"));
  TEST_ASSERT_FALSE(tokenIgual("abc123", "abc124"));
  TEST_ASSERT_FALSE(tokenIgual("abc123", "abc12"));
  TEST_ASSERT_FALSE(tokenIgual("", ""));
  TEST_ASSERT_FALSE(tokenIgual(nullptr, "a"));
}

static void test_nome_da_rede() {
  char s[40];
  nomeDaRede(s, sizeof(s), "Ninho", "Casa Sede");
  TEST_ASSERT_EQUAL_STRING("Ninho-Casa-Sede", s);
  nomeDaRede(s, sizeof(s), "BemTeVi", "Estação 1");  // acento sai
  TEST_ASSERT_EQUAL_STRING("BemTeVi-Estacao-1", s);
  nomeDaRede(s, sizeof(s), "SabiaLite", "Sabiá Lite");
  TEST_ASSERT_EQUAL_STRING("SabiaLite-Sabia-Lite", s);
  nomeDaRede(s, sizeof(s), "Ninho", "Ação ÚNICA!");
  TEST_ASSERT_EQUAL_STRING("Ninho-Acao-UNICA", s);
  nomeDaRede(s, 8, "Ninho", "Casa");
  TEST_ASSERT_EQUAL_STRING("Ninho-C", s);
  char g[40];  // o Wi-Fi aceita no máximo 32 letras
  nomeDaRede(g, sizeof(g), "BemTeVi", "Estacao do cacaueiro de cima");
  TEST_ASSERT_EQUAL_STRING("BemTeVi-Estacao-do-cacaueiro-de-", g);
  TEST_ASSERT_EQUAL_UINT(32, strlen(g));
}

static void test_copiar_texto() {
  char s[4];
  TEST_ASSERT_TRUE(copiarTexto(s, sizeof(s), "abc"));
  TEST_ASSERT_FALSE(copiarTexto(s, sizeof(s), "abcd"));
  TEST_ASSERT_EQUAL_STRING("abc", s);
}

static void test_config_base() {
  ConfigBase c;
  strcpy(c.nome, "Ninho");
  strcpy(c.senha_ajustes, "1234");
  strcpy(c.senha_wifi, "12345678");
  TEST_ASSERT_NULL(validarConfigBase(c));
  c.nuvem = true;
  TEST_ASSERT_NOT_NULL(validarConfigBase(c));  // sem endereço
  strcpy(c.nuvem_url, "https://script.google.com/macros/s/x/exec");
  TEST_ASSERT_NULL(validarConfigBase(c));
  strcpy(c.senha_wifi, "1234567");
  TEST_ASSERT_NOT_NULL(validarConfigBase(c));
}

static const char* const MARCA_DO_NINHO = "fw-ecossistema:ninho;";

static const char* outroNaImagem(const char* imagem, size_t pedaco) {
  static LeitorDeMarca leitor(MARCA_DO_NINHO);
  leitor.reiniciar();
  const size_t n = strlen(imagem);
  for (size_t i = 0; i < n; i += pedaco)
    leitor.alimentar(reinterpret_cast<const uint8_t*>(imagem) + i, n - i < pedaco ? n - i : pedaco);
  return leitor.outro();
}

static void test_marca_do_firmware() {
  // Partida em qualquer lugar entre dois pedaços
  for (size_t pedaco = 1; pedaco <= 30; pedaco++) {
    TEST_ASSERT_EQUAL_STRING("bemtevi", outroNaImagem("xx\x01yy fw-ecossistema:bemtevi; zz", pedaco));
    TEST_ASSERT_EQUAL_STRING("", outroNaImagem("abc fw-ecossistema:ninho; def", pedaco));
  }
  TEST_ASSERT_EQUAL_STRING("", outroNaImagem("firmware antigo, sem marca nenhuma", 7));
  TEST_ASSERT_EQUAL_STRING("nin", outroNaImagem("fw-ecossistema:nin;", 4));
  TEST_ASSERT_EQUAL_STRING("ninho2", outroNaImagem("fw-ecossistema:ninho2;", 4));
  TEST_ASSERT_EQUAL_STRING("", outroNaImagem("fw-ecossistema:; fw-ecossistema:NAO;", 4));
  TEST_ASSERT_EQUAL_STRING("joaodebarro", outroNaImagem("ffw-ecossistema:joaodebarro;", 3));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_solo_ida_e_volta);
  RUN_TEST(test_clima_temperatura_negativa);
  RUN_TEST(test_vento_e_rega);
  RUN_TEST(test_ordem);
  RUN_TEST(test_mensagem_errada);
  RUN_TEST(test_token);
  RUN_TEST(test_nome_da_rede);
  RUN_TEST(test_copiar_texto);
  RUN_TEST(test_config_base);
  RUN_TEST(test_marca_do_firmware);
  return UNITY_END();
}
