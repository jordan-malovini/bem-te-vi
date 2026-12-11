// BEM-TE-VI - contas das medidas (lógica pura, testável no computador).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace bemtevi {

// Pluviômetro basculante: cada basculada vale `mmPorPulso` (0,2 mm no do Sabiá).
inline float chuvaMm(uint32_t pulsos, float mmPorPulso = 0.2f) { return pulsos * mmPorPulso; }

// Anemômetro de conchas (reed, um pulso por volta): m/s = pulsos por segundo x fator.
// 0,667 é o comum (2,4 km/h por Hz), o mesmo padrão do Sabiá.
inline float ventoMs(uint32_t pulsos, uint32_t intervaloMs, float fator = 0.667f) {
  return intervaloMs ? pulsos * 1000.0f / intervaloMs * fator : 0.0f;
}

// Rumo de 0 a 7 (N, NE, L, SE, S, SO, O, NO) a partir dos graus.
uint8_t rumo(float graus);

// Contador de chuva do dia: zera na virada do dia (hora local).
class ChuvaDoDia {
 public:
  // `dia` = número do dia local (ex.: (agora + fuso) / 86400). Devolve a chuva do dia em mm.
  float atualizar(uint32_t pulsosTotais, uint32_t dia, float mmPorPulso = 0.2f);

 private:
  uint32_t dia_ = 0, base_ = 0;
  bool iniciado_ = false;
};

// Série circular de pontos [tempo, valor x10] para o gráfico (sem cartão SD).
template <size_t N>
class Serie {
 public:
  void guardar(uint32_t tempo, int16_t valor_x10) {
    pontos_[fim_] = {tempo, valor_x10};
    fim_ = (fim_ + 1) % N;
    if (quantos_ < N) quantos_++;
  }
  size_t quantos() const { return quantos_; }
  // i = 0 é o mais antigo
  void ponto(size_t i, uint32_t& tempo, int16_t& valor_x10) const {
    const auto& p = pontos_[(fim_ + N - quantos_ + i) % N];
    tempo = p.tempo;
    valor_x10 = p.valor;
  }

 private:
  struct P { uint32_t tempo; int16_t valor; };
  P pontos_[N] = {};
  size_t fim_ = 0, quantos_ = 0;
};

}  // namespace bemtevi
