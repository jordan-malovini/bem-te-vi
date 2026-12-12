// BEM-TE-VI - contas das medidas (lógica pura, testável no computador).
#pragma once

#include <math.h>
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

// Luz do VEML7700 em lux (ganho 1/8, integração de 25 ms). Igual ao Sabiá.
// 1,8432 lux por contagem cobre até cerca de 120 mil lux (sol pleno).
inline float luxDoVeml7700(uint16_t bruto) { return bruto * 1.8432f; }

// Calibração da estação, gravada na placa e mudada em Ajustes > Estação.
struct Calibracao {
  float mmPorBasculada = 0.2f;   // pluviômetro: calibração com seringa
  float ventoMsPorHz = 0.667f;   // anemômetro: m/s para cada pulso por segundo
  float ajusteTempC = 0.0f;      // correção do BME280 contra um termômetro de referência
};
// nullptr se está tudo dentro da faixa, ou o motivo do erro.
const char* validarCalibracao(const Calibracao& c);

// Anemômetro, igual ao do Sabiá: guarda os pulsos segundo a segundo (10 min).
//   vento médio = média dos últimos 2 min
//   rajada      = maior média de 3 s nos últimos 10 min
class JanelaVento {
 public:
  static constexpr uint16_t SEGUNDOS = 600, MEDIA_S = 120, RAJADA_S = 3;
  // Chamar sempre no loop com o total de pulsos e o millis().
  void tick(uint32_t pulsosTotais, uint32_t agoraMs);
  float mediaMs(float msPorHz) const;    // NAN nos primeiros 10 s
  float rajadaMs(float msPorHz) const;   // NAN nos primeiros 10 s

 private:
  uint16_t segundo(uint16_t atras) const { return porSegundo_[(indice_ + SEGUNDOS - 1 - atras) % SEGUNDOS]; }
  uint16_t porSegundo_[SEGUNDOS] = {};
  uint16_t indice_ = 0, preenchidos_ = 0;
  uint32_t ultimoSegundoMs_ = 0, contagemAnterior_ = 0;
  bool iniciado_ = false;
};

// Filtro de leituras impossíveis do sensor de clima (copiado do Sabiá, Filtro.h).
// Uma leitura que salta mais do que o clima consegue variar desde a última aceita
// é descartada (fio mal encostado, sensor religando). Se o salto se repete em
// leituras seguidas, o valor novo é real e passa a valer.
class FiltroSalto {
 public:
  FiltroSalto(float maxPorMin, float minimo, uint8_t repeticoes = 3)
      : maxPorMin_(maxPorMin), minimo_(minimo), repeticoes_(repeticoes) {}

  // Devolve o valor se ele for aceito, ou NAN se for descartado.
  float filtrar(float valor, uint32_t agoraMs) {
    if (isnan(valor)) return NAN;
    if (isnan(ultimo_) || agoraMs - ultimoMs_ > 30UL * 60UL * 1000UL) return aceitar(valor, agoraMs);
    float minutos = (agoraMs - ultimoMs_) / 60000.0f;
    float limite = maxPorMin_ * minutos;
    if (limite < minimo_) limite = minimo_;
    if (fabsf(valor - ultimo_) <= limite) return aceitar(valor, agoraMs);
    if (++saltos_ >= repeticoes_ && fabsf(valor - suspeito_) <= limite) return aceitar(valor, agoraMs);
    if (saltos_ == 1 || fabsf(valor - suspeito_) > limite) saltos_ = 1;
    suspeito_ = valor;
    descartadas_++;
    return NAN;
  }
  void reiniciar() { ultimo_ = NAN; saltos_ = 0; }
  uint32_t descartadas() const { return descartadas_; }

 private:
  float aceitar(float valor, uint32_t agoraMs) {
    ultimo_ = valor;
    ultimoMs_ = agoraMs;
    saltos_ = 0;
    return valor;
  }
  float maxPorMin_, minimo_;
  uint8_t repeticoes_;
  float ultimo_ = NAN, suspeito_ = NAN;
  uint32_t ultimoMs_ = 0, descartadas_ = 0;
  uint8_t saltos_ = 0;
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
