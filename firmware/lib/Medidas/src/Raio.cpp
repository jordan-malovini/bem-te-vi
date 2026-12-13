#include "Raio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace bemtevi {

uint8_t kmDoAs3935(uint8_t registro07) {
  const uint8_t v = registro07 & 0x3F;
  // Os degraus que o chip usa; qualquer outro valor é leitura ruim.
  static const uint8_t DEGRAUS[] = {1, 5, 6, 8, 10, 12, 14, 17, 20, 24, 27, 31, 34, 37, 40};
  for (uint8_t d : DEGRAUS)
    if (v == d) return v;
  return 0;
}

const char* textoTendencia(Tendencia t) {
  switch (t) {
    case Tendencia::Aproximando: return "aproximando";
    case Tendencia::Afastando: return "afastando";
    case Tendencia::Parada: return "parada";
    default: return nullptr;
  }
}

void RaiosRecentes::registrar(uint32_t tempo, uint8_t km) {
  tempo_[prox_] = tempo;
  km_[prox_] = km;
  prox_ = (prox_ + 1) % MAXIMO;
  if (n_ < MAXIMO) n_++;
}

uint8_t RaiosRecentes::maisPertoKm(uint32_t agora) const {
  uint8_t menor = 0;
  for (size_t i = 0; i < n_; i++) {
    if (agora - tempo_[i] > JANELA_PERTO_S || tempo_[i] > agora || km_[i] == 0) continue;
    if (menor == 0 || km_[i] < menor) menor = km_[i];
  }
  return menor;
}

uint16_t RaiosRecentes::naUltimaHora(uint32_t agora) const {
  uint16_t n = 0;
  for (size_t i = 0; i < n_; i++)
    if (tempo_[i] <= agora && agora - tempo_[i] <= JANELA_CONTAGEM_S) n++;
  return n;
}

Tendencia RaiosRecentes::tendencia(uint32_t agora) const {
  // Os da última meia hora, do mais antigo ao mais novo
  uint8_t kms[MAXIMO];
  size_t n = 0;
  for (size_t k = 0; k < n_; k++) {
    const size_t i = (prox_ + MAXIMO - n_ + k) % MAXIMO;
    if (tempo_[i] <= agora && agora - tempo_[i] <= JANELA_PERTO_S && km_[i]) kms[n++] = km_[i];
  }
  if (n < 4) return Tendencia::SemDados;
  const size_t meio = n / 2;
  float antes = 0, depois = 0;
  for (size_t i = 0; i < meio; i++) antes += kms[i];
  for (size_t i = n - meio; i < n; i++) depois += kms[i];
  const float diferenca = (depois - antes) / meio;
  if (diferenca <= -3) return Tendencia::Aproximando;
  if (diferenca >= 3) return Tendencia::Afastando;
  return Tendencia::Parada;
}

bool lerLinhaRaio(const char* linha, uint16_t& minutoDoDia, uint8_t& km, uint32_t& energia) {
  if (linha == nullptr || linha[0] != 'D' || linha[1] != ';' || strlen(linha) < 9 || linha[4] != ':') return false;
  const int h = atoi(linha + 2), m = atoi(linha + 5);
  if (h < 0 || h > 23 || m < 0 || m > 59 || linha[7] != ';') return false;
  char* fim = nullptr;
  const long k = strtol(linha + 8, &fim, 10);
  if (fim == linha + 8 || k < 1 || k > 40) return false;
  minutoDoDia = static_cast<uint16_t>(h * 60 + m);
  km = static_cast<uint8_t>(k);
  energia = *fim == ';' ? static_cast<uint32_t>(strtoul(fim + 1, nullptr, 10)) : 0;
  return true;
}

void formatarLinhaRaio(char* saida, size_t tamanho, uint16_t minutoDoDia, uint8_t km, uint32_t energia) {
  snprintf(saida, tamanho, "D;%02u:%02u;%u;%lu", static_cast<unsigned>(minutoDoDia / 60 % 24),
           static_cast<unsigned>(minutoDoDia % 60), static_cast<unsigned>(km), static_cast<unsigned long>(energia));
}

}  // namespace bemtevi
