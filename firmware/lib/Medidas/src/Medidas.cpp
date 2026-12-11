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

}  // namespace bemtevi
