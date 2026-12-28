#include "Medidas.h"

#include <math.h>

namespace bemtevi {

uint8_t rumo(float graus) {
  float g = fmodf(graus, 360.0f);
  if (g < 0) g += 360.0f;
  return static_cast<uint8_t>(lroundf(g / 45.0f) % 8);
}

float ChuvaDoDia::atualizar(uint32_t pulsosTotais, uint32_t dia, float mmPorPulso) {
  if (!iniciado_ || dia != dia_) {
    iniciado_ = true;
    dia_ = dia;
    base_ = pulsosTotais;
  }
  return chuvaMm(pulsosTotais - base_, mmPorPulso);
}

const char* validarCalibracao(const Calibracao& c) {
  if (!(c.mmPorBasculada >= 0.01f && c.mmPorBasculada <= 2.0f)) return "chuva por basculada fora de 0,01 a 2 mm";
  if (!(c.ventoMsPorHz >= 0.05f && c.ventoMsPorHz <= 10.0f)) return "fator do anemometro fora de 0,05 a 10";
  if (!(c.ajusteTempC >= -10.0f && c.ajusteTempC <= 10.0f)) return "correcao da temperatura fora de -10 a 10 C";
  return nullptr;
}

void JanelaVento::tick(uint32_t pulsosTotais, uint32_t agoraMs) {
  if (!iniciado_) {
    iniciado_ = true;
    contagemAnterior_ = pulsosTotais;
    ultimoSegundoMs_ = agoraMs;
    return;
  }
  const uint32_t passados = (agoraMs - ultimoSegundoMs_) / 1000;
  if (passados == 0) return;
  ultimoSegundoMs_ += passados * 1000;
  const uint32_t n = pulsosTotais - contagemAnterior_;
  contagemAnterior_ = pulsosTotais;
  // Se o loop atrasou (ex.: envio ao Drive), os pulsos do atraso são divididos pelos segundos
  // que passaram. Todos num segundo só viravam uma rajada que não houve.
  const uint32_t guardar = passados < SEGUNDOS ? passados : SEGUNDOS;
  for (uint32_t k = 0; k < guardar; k++) {
    const uint32_t parte = static_cast<uint32_t>(static_cast<uint64_t>(n) * (k + 1) / passados -
                                                 static_cast<uint64_t>(n) * k / passados);
    porSegundo_[indice_] = static_cast<uint16_t>(parte > 65535 ? 65535 : parte);
    indice_ = (indice_ + 1) % SEGUNDOS;
    if (preenchidos_ < SEGUNDOS) preenchidos_++;
  }
}

float JanelaVento::mediaMs(float msPorHz) const {
  if (preenchidos_ < 10) return NAN;
  const uint16_t n = preenchidos_ < MEDIA_S ? preenchidos_ : MEDIA_S;
  uint32_t soma = 0;
  for (uint16_t i = 0; i < n; i++) soma += segundo(i);
  return static_cast<float>(soma) / n * msPorHz;
}

float JanelaVento::rajadaMs(float msPorHz) const {
  if (preenchidos_ < 10) return NAN;
  uint32_t maior = 0;
  for (uint16_t i = 0; i + RAJADA_S <= preenchidos_; i++) {
    uint32_t soma = 0;
    for (uint16_t k = 0; k < RAJADA_S; k++) soma += segundo(i + k);
    if (soma > maior) maior = soma;
  }
  return static_cast<float>(maior) / RAJADA_S * msPorHz;
}

}  // namespace bemtevi
