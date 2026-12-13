#include "Ajustes.h"

#include <string.h>

namespace comum {

uint32_t crc32(const uint8_t* dados, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    c ^= dados[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

static uint16_t ler16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
static void por32(uint8_t* p, uint32_t v) { for (int k = 0; k < 4; k++) p[k] = (v >> (8 * k)) & 0xFF; }
static uint32_t ler32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

uint8_t totalDePedacos(size_t tamanho) {
  if (tamanho == 0 || tamanho > DOCUMENTO_MAX) return 0;
  return static_cast<uint8_t>((tamanho + PEDACO_MAX - 1) / PEDACO_MAX);
}

size_t montarPedaco(uint8_t* m, uint16_t id, uint16_t numero, uint8_t transferencia, const std::string& documento, uint8_t parte) {
  const uint8_t total = totalDePedacos(documento.size());
  if (!total || parte >= total) return 0;
  const size_t ini = static_cast<size_t>(parte) * PEDACO_MAX;
  const size_t n = documento.size() - ini < PEDACO_MAX ? documento.size() - ini : PEDACO_MAX;
  montarCabecalho(m, Cabecalho{TipoMensagem::Ajustes, id, numero, 0});
  m[8] = transferencia;
  m[9] = parte;
  m[10] = total;
  m[11] = static_cast<uint8_t>(n);
  por32(m + 12, crc32(reinterpret_cast<const uint8_t*>(documento.data()), documento.size()));
  memcpy(m + 16, documento.data() + ini, n);
  return 16 + n;
}

void montarAjustesOk(uint8_t* m, uint16_t id, uint16_t numero, uint8_t transferencia, uint8_t proximo, Resultado r, uint8_t direcao) {
  memset(m, 0, TAMANHO_MENSAGEM);
  montarCabecalho(m, Cabecalho{TipoMensagem::AjustesOk, id, numero, 0});
  m[8] = transferencia;
  m[9] = proximo;
  m[10] = static_cast<uint8_t>(r);
  m[11] = direcao;
}

bool lerPedaco(const uint8_t* m, size_t n, Pedaco& p) {
  if (n < 17 || m[0] != VERSAO_MENSAGEM || m[1] != static_cast<uint8_t>(TipoMensagem::Ajustes)) return false;
  p.id = ler16(m + 2);
  p.transferencia = m[8];
  p.parte = m[9];
  p.total = m[10];
  p.tamanho = m[11];
  p.crc = ler32(m + 12);
  p.dados = m + 16;
  return p.total > 0 && p.parte < p.total && p.tamanho > 0 && p.tamanho <= PEDACO_MAX && n == 16u + p.tamanho;
}

bool lerAjustesOk(const uint8_t* m, size_t n, AjustesOk& a) {
  if (n != TAMANHO_MENSAGEM || m[0] != VERSAO_MENSAGEM || m[1] != static_cast<uint8_t>(TipoMensagem::AjustesOk)) return false;
  a.id = ler16(m + 2);
  a.transferencia = m[8];
  a.proximo = m[9];
  a.resultado = static_cast<Resultado>(m[10]);
  a.direcao = m[11];
  return true;
}

void Montador::limpar() {
  doc_.clear();
  ativo_ = completo_ = crcErrado_ = false;
  proximo_ = total_ = 0;
}

uint8_t Montador::receber(const Pedaco& p) {
  // Documento novo: começa do zero (só pelo primeiro pedaço)
  if (!ativo_ || p.transferencia != transferencia_ || p.total != total_ || p.crc != crc_) {
    if (p.parte != 0) return ativo_ && p.transferencia == transferencia_ ? proximo_ : 0;
    limpar();
    ativo_ = true;
    transferencia_ = p.transferencia;
    total_ = p.total;
    crc_ = p.crc;
  }
  if (completo_) return total_;                    // o último pedaço chegou de novo
  if (p.parte + 1 == proximo_) return proximo_;    // repetido: a confirmação se perdeu
  if (p.parte != proximo_) return proximo_;        // fora de ordem
  doc_.append(reinterpret_cast<const char*>(p.dados), p.tamanho);
  if (doc_.size() > DOCUMENTO_MAX) {
    limpar();
    return 0;
  }
  proximo_++;
  if (proximo_ == total_) {
    if (crc32(reinterpret_cast<const uint8_t*>(doc_.data()), doc_.size()) == crc_) completo_ = true;
    else {
      crcErrado_ = true;
      ativo_ = false;
      doc_.clear();
      proximo_ = 0;
      return 0;
    }
  }
  return proximo_;
}

void Enviador::comecar(const std::string& documento, uint8_t transferencia) {
  doc_ = documento;
  transferencia_ = transferencia;
  parte_ = 0;
  total_ = totalDePedacos(documento.size());
  tentativas_ = 0;
  terminou_ = false;
  resultado_ = Resultado::Seguindo;
  ativo_ = total_ > 0;
  if (!total_) resultado_ = Resultado::Grande;
}

size_t Enviador::proximaMensagem(uint8_t* m, uint16_t id, uint16_t numero) {
  if (!ativo_ || terminou_) return 0;
  if (tentativas_ >= TENTATIVAS) {
    ativo_ = false;  // desiste por ora
    return 0;
  }
  tentativas_++;
  return montarPedaco(m, id, numero, transferencia_, doc_, parte_);
}

void Enviador::confirmado(const AjustesOk& a) {
  if (!ativo_ || a.transferencia != transferencia_) return;
  if (a.resultado == Resultado::Recusado || a.resultado == Resultado::CrcErrado || a.resultado == Resultado::Grande) {
    resultado_ = a.resultado;
    ativo_ = false;
    return;
  }
  if (a.proximo >= total_) {
    terminou_ = true;
    resultado_ = a.resultado == Resultado::Aplicado ? Resultado::Aplicado : Resultado::Seguindo;
    ativo_ = false;
    return;
  }
  if (a.proximo != parte_) tentativas_ = 0;  // andou (ou voltou para o esperado)
  parte_ = a.proximo;
}

}  // namespace comum
