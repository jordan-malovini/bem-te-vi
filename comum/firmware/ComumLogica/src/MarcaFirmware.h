// COMUM - marca que cada firmware leva dentro dele ("fw-ecossistema:<módulo>;"), para um
// módulo recusar o arquivo de outro quando se grava pelo Wi-Fi (lógica pura, testada no
// computador). Firmware antigo, sem marca, continua sendo aceito.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace comum {

class LeitorDeMarca {
 public:
  // `minha` = a marca deste módulo, ex.: "fw-ecossistema:ninho;". Precisa continuar
  // existindo enquanto o leitor for usado (o começo dela, até ':', é o que se procura).
  explicit LeitorDeMarca(const char* minha);
  void reiniciar();
  // Os pedaços do arquivo, na ordem. A marca pode vir partida entre dois pedaços.
  void alimentar(const uint8_t* dados, size_t n);
  // "" enquanto não apareceu marca de outro módulo; senão, o nome dele.
  const char* outro() const { return outro_; }

 private:
  const char* minha_;
  size_t prefixo_ = 0;  // tamanho de "fw-ecossistema:"
  size_t casados_ = 0;  // letras do prefixo já vistas
  char nome_[16] = "";  // nome em leitura
  size_t n_ = 0;
  char outro_[16] = "";
};

}  // namespace comum
