#include "Mensagem.h"

#include <string.h>

namespace comum {

static void p16(uint8_t* m, size_t i, uint16_t v) { m[i] = v & 0xFF; m[i + 1] = v >> 8; }
static uint16_t l16(const uint8_t* m, size_t i) { return uint16_t(m[i] | (m[i + 1] << 8)); }

void montarCabecalho(uint8_t* m, const Cabecalho& c) {
  memset(m, 0, TAMANHO_MENSAGEM);
  m[0] = VERSAO_MENSAGEM;
  m[1] = static_cast<uint8_t>(c.tipo);
  p16(m, 2, c.id);
  p16(m, 4, c.numero);
  p16(m, 6, c.idade_s);
}

bool lerCabecalho(const uint8_t* m, size_t tamanho, Cabecalho& c) {
  if (tamanho != TAMANHO_MENSAGEM || m[0] != VERSAO_MENSAGEM) return false;
  c.tipo = static_cast<TipoMensagem>(m[1]);
  c.id = l16(m, 2);
  c.numero = l16(m, 4);
  c.idade_s = l16(m, 6);
  return true;
}

void montarSolo(uint8_t* m, const Cabecalho& c, const DadosSolo& d) {
  montarCabecalho(m, c);
  m[1] = static_cast<uint8_t>(TipoMensagem::Solo);
  p16(m, 8, d.umidade1_x10);
  p16(m, 10, d.umidade2_x10);
  p16(m, 12, d.bateria_mV);
  m[14] = d.estado;
  m[15] = d.avisos;
}

DadosSolo lerSolo(const uint8_t* m) {
  return DadosSolo{l16(m, 8), l16(m, 10), l16(m, 12), m[14], m[15]};
}

void montarClima(uint8_t* m, const Cabecalho& c, const DadosClima& d) {
  montarCabecalho(m, c);
  m[1] = static_cast<uint8_t>(TipoMensagem::Clima);
  p16(m, 8, static_cast<uint16_t>(d.temperatura_x10));
  p16(m, 10, d.umidade_x10);
  p16(m, 12, d.pressao_x10);
  p16(m, 14, d.chuva_x10);
}

DadosClima lerClima(const uint8_t* m) {
  return DadosClima{static_cast<int16_t>(l16(m, 8)), l16(m, 10), l16(m, 12), l16(m, 14)};
}

void montarVento(uint8_t* m, const Cabecalho& c, const DadosVento& d) {
  montarCabecalho(m, c);
  m[1] = static_cast<uint8_t>(TipoMensagem::Vento);
  p16(m, 8, d.vento_x10);
  p16(m, 10, d.rajada_x10);
  p16(m, 12, d.direcao);
  m[14] = d.raio_km;
  m[15] = d.raios;
}

DadosVento lerVento(const uint8_t* m) {
  return DadosVento{l16(m, 8), l16(m, 10), l16(m, 12), m[14], m[15]};
}

void montarRega(uint8_t* m, const Cabecalho& c, const DadosRega& d) {
  montarCabecalho(m, c);
  m[1] = static_cast<uint8_t>(TipoMensagem::Rega);
  m[8] = d.setor;
  m[9] = d.bomba;
  p16(m, 10, d.restante_s);
  p16(m, 12, d.fila);
  p16(m, 14, d.avisos);
}

DadosRega lerRega(const uint8_t* m) {
  return DadosRega{m[8], m[9], l16(m, 10), l16(m, 12), l16(m, 14)};
}

void montarOrdem(uint8_t* m, const Cabecalho& c, const DadosOrdem& d) {
  montarCabecalho(m, c);
  m[1] = static_cast<uint8_t>(TipoMensagem::Ordem);
  p16(m, 8, d.para);
  m[10] = static_cast<uint8_t>(d.pedido);
  m[11] = d.prazo_min;
  if (d.pedido == Pedido::Hora || d.pedido == Pedido::LerAs) {
    p16(m, 12, static_cast<uint16_t>(d.hora & 0xFFFF));
    p16(m, 14, static_cast<uint16_t>(d.hora >> 16));
  } else {
    m[12] = d.valor1;
    m[13] = 0;
    p16(m, 14, d.valor2);
  }
}

DadosOrdem lerOrdem(const uint8_t* m) {
  DadosOrdem d{};
  d.para = l16(m, 8);
  d.pedido = static_cast<Pedido>(m[10]);
  d.prazo_min = m[11];
  if (d.pedido == Pedido::Hora || d.pedido == Pedido::LerAs) {
    d.hora = static_cast<uint32_t>(l16(m, 12)) | (static_cast<uint32_t>(l16(m, 14)) << 16);
  } else {
    d.valor1 = m[12];
    d.valor2 = l16(m, 14);
  }
  return d;
}

bool ordemValeParaMim(const Cabecalho& c, const DadosOrdem& d, uint16_t meu_id) {
  if (c.tipo != TipoMensagem::Ordem) return false;
  if (d.para != PARA_TODOS && d.para != meu_id) return false;
  return d.prazo_min == 0 || c.idade_s <= static_cast<uint32_t>(d.prazo_min) * 60;
}

}  // namespace comum
