// BEM-TE-VI - o resumo de 5 minutos para o rádio.
//
// A estação mede a cada 5 s (a página mostra em tempo real), mas manda ao Ninho só um resumo
// a cada 5 min: a média de cada medida no período e a maior rajada. Assim o rádio (LoRa é lento)
// não fica ocupado e o Ninho e o Sabiá Lite recebem um valor que não pula de leitura em leitura.
#pragma once

#include <math.h>
#include <stdint.h>

namespace bemtevi {

class Resumo {
 public:
  struct Valores {
    float temperatura = NAN, umidade = NAN, pressao = NAN, luz = NAN, vento = NAN, rajada = NAN;
    uint16_t leituras = 0;
  };

  // Uma leitura (NAN = sem aquela medida desta vez)
  void somar(float temperatura, float umidade, float pressao, float luz, float vento, float rajada);
  // Fecha o período: devolve as médias (e a maior rajada) e começa outro.
  Valores fechar();
  uint16_t leituras() const { return n_; }

 private:
  struct Media {
    double soma = 0;
    uint16_t n = 0;
    void somar(float v) { if (!isnan(v)) { soma += v; n++; } }
    float valor() const { return n ? static_cast<float>(soma / n) : NAN; }
  };
  Media t_, u_, p_, l_, v_;
  float rajada_ = NAN;
  uint16_t n_ = 0;
};

}  // namespace bemtevi
