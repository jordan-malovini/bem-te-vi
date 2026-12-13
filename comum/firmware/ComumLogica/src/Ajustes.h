// COMUM - ajustes de um módulo pelo rádio, em pedaços (lógica pura, testada no computador).
//
// O documento de ajustes (o mesmo JSON do /api/config do módulo) não cabe numa
// mensagem de rádio. Ele vai em pedaços de até PEDACO_MAX bytes, um de cada vez:
// quem recebe confirma cada pedaço (AjustesOk) e quem manda só segue depois da
// confirmação (ou manda o mesmo de novo). No fim, o CRC-32 do documento inteiro
// confere que nada veio trocado. Vale nos dois sentidos:
//   Ninho -> módulo: ajustes novos (Salvar no Ninho);
//   módulo -> Ninho: os ajustes atuais (quando o Ninho pede, para ter a cópia dele).
//
// Pedaço (TipoMensagem::Ajustes), 16 + n bytes:
//   0-7   cabeçalho comum (tipo 7; ID = o módulo de quem são os ajustes)
//   8     transferência (muda a cada documento novo; a confirmação repete)
//   9     pedaço (0 a total-1)
//   10    total de pedaços
//   11    tamanho deste pedaço (n, até PEDACO_MAX)
//   12-15 CRC-32 do documento inteiro
//   16... os n bytes
// Confirmação (TipoMensagem::AjustesOk), 16 bytes:
//   8     transferência
//   9     próximo pedaço esperado (= total quando acabou)
//   10    resultado (Resultado)
//   11    direção: 0 = ajustes para o módulo, 1 = ajustes do módulo para o Ninho
//   12-15 reservado
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>

#include "Mensagem.h"

namespace comum {

constexpr size_t PEDACO_MAX = 180;  // cabe no LoRa (255) e no ESP-NOW (250) com folga
constexpr size_t PEDACO_MENSAGEM_MAX = 16 + PEDACO_MAX;
constexpr size_t DOCUMENTO_MAX = PEDACO_MAX * 80;  // 14 KB, mais que qualquer ajuste de hoje

enum class Resultado : uint8_t { Seguindo = 0, Aplicado = 1, Recusado = 2, CrcErrado = 3, Grande = 4 };

uint32_t crc32(const uint8_t* dados, size_t n);

// Monta o pedaço `parte` do documento. Devolve o tamanho da mensagem (0 = parte não existe).
size_t montarPedaco(uint8_t* m, uint16_t id, uint16_t numero, uint8_t transferencia, const std::string& documento, uint8_t parte);
uint8_t totalDePedacos(size_t tamanho_documento);
void montarAjustesOk(uint8_t* m, uint16_t id, uint16_t numero, uint8_t transferencia, uint8_t proximo, Resultado r, uint8_t direcao);

struct Pedaco {
  uint16_t id = 0;
  uint8_t transferencia = 0, parte = 0, total = 0, tamanho = 0;
  uint32_t crc = 0;
  const uint8_t* dados = nullptr;
};
bool lerPedaco(const uint8_t* m, size_t n, Pedaco& p);  // false = não é um pedaço válido

struct AjustesOk {
  uint16_t id = 0;
  uint8_t transferencia = 0, proximo = 0, direcao = 0;
  Resultado resultado = Resultado::Seguindo;
};
bool lerAjustesOk(const uint8_t* m, size_t n, AjustesOk& a);

// Quem recebe: junta os pedaços na ordem. Pedaço repetido (a confirmação se perdeu)
// é aceito de novo sem estragar nada; pedaço fora de ordem é ignorado e a confirmação
// diz qual é o esperado.
class Montador {
 public:
  // Devolve o próximo pedaço esperado (= total quando o documento está completo e o CRC confere).
  uint8_t receber(const Pedaco& p);
  bool completo() const { return completo_; }
  bool crcErrado() const { return crcErrado_; }
  uint8_t transferencia() const { return transferencia_; }
  const std::string& documento() const { return doc_; }
  void limpar();

 private:
  std::string doc_;
  uint8_t transferencia_ = 0, proximo_ = 0, total_ = 0;
  uint32_t crc_ = 0;
  bool ativo_ = false, completo_ = false, crcErrado_ = false;
};

// Quem manda: um documento, um pedaço por vez, confirmado. Depois de TENTATIVAS
// sem confirmação do mesmo pedaço, desiste (tenta de novo quando o módulo der notícia).
class Enviador {
 public:
  static constexpr uint8_t TENTATIVAS = 4;
  void comecar(const std::string& documento, uint8_t transferencia);
  bool ativo() const { return ativo_; }
  bool terminou() const { return terminou_; }  // o outro lado confirmou o último pedaço
  Resultado resultado() const { return resultado_; }
  // Pedaço a mandar agora (ou de novo). 0 = nada a mandar (terminou ou desistiu).
  size_t proximaMensagem(uint8_t* m, uint16_t id, uint16_t numero);
  void confirmado(const AjustesOk& a);  // chegou a confirmação
  uint8_t transferencia() const { return transferencia_; }
  uint8_t parte() const { return parte_; }
  uint8_t total() const { return total_; }

 private:
  std::string doc_;
  uint8_t transferencia_ = 0, parte_ = 0, total_ = 0, tentativas_ = 0;
  bool ativo_ = false, terminou_ = false;
  Resultado resultado_ = Resultado::Seguindo;
};

}  // namespace comum
