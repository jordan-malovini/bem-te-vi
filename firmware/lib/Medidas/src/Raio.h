// BEM-TE-VI - contas do detector de raios AS3935, sem depender da placa
// (testadas no computador: pio test -e native).
//
// O AS3935 não diz a direção, só a distância estimada da frente da tempestade,
// em degraus: 1 (em cima), 5, 6, 8, 10, 12, 14, 17, 20, 24, 27, 31, 34, 37 e
// 40 km. O valor do registrador 0x07 já é a distância em km; 63 (0x3F) é
// "fora do alcance". A "energia" é um número relativo, sem unidade.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace bemtevi {

constexpr uint8_t RAIO_EM_CIMA_KM = 1;

// Distância (km) a partir do registrador 0x07. 0 = fora do alcance ou valor inválido.
uint8_t kmDoAs3935(uint8_t registro07);

// Energia (20 bits) a partir dos registradores 0x04, 0x05 e 0x06.
inline uint32_t energiaDoAs3935(uint8_t r04, uint8_t r05, uint8_t r06) {
  return static_cast<uint32_t>(r04) | static_cast<uint32_t>(r05) << 8 | static_cast<uint32_t>(r06 & 0x1F) << 16;
}

enum class Tendencia : uint8_t { SemDados, Aproximando, Afastando, Parada };
const char* textoTendencia(Tendencia t);  // "aproximando", "afastando", "parada" ou nullptr

// Os últimos raios na memória, para o cartão "Raio mais perto":
// o mais perto da última meia hora, quantos na última hora e se a tempestade
// está chegando ou indo embora.
class RaiosRecentes {
 public:
  static constexpr size_t MAXIMO = 64;
  static constexpr uint32_t JANELA_PERTO_S = 1800;  // "mais perto" e tendência: última meia hora
  static constexpr uint32_t JANELA_CONTAGEM_S = 3600;

  void registrar(uint32_t tempo, uint8_t km);
  uint8_t maisPertoKm(uint32_t agora) const;   // 0 = nenhum na última meia hora
  uint16_t naUltimaHora(uint32_t agora) const;  // até MAXIMO
  uint32_t ultimoTempo() const { return n_ ? tempo_[(prox_ + MAXIMO - 1) % MAXIMO] : 0; }
  uint8_t ultimoKm() const { return n_ ? km_[(prox_ + MAXIMO - 1) % MAXIMO] : 0; }
  // Compara a distância média da metade mais antiga com a da mais nova dos
  // raios da última meia hora (pelo menos 4). Diferença de 3 km ou mais.
  Tendencia tendencia(uint32_t agora) const;

 private:
  uint32_t tempo_[MAXIMO] = {};
  uint8_t km_[MAXIMO] = {};
  size_t n_ = 0, prox_ = 0;
};

// Contagem do dia (para a Semana e o Mês e para o cartão).
struct RaiosDoDia {
  uint16_t quantos = 0;
  uint8_t menorKm = 0;  // 0 = nenhum
  void somar(uint8_t km) {
    if (quantos < UINT16_MAX) quantos++;
    if (km && (menorKm == 0 || km < menorKm)) menorKm = km;
  }
};

// Linha do raio no arquivo do dia: "D;HH:MM;km;energia". Devolve false se não for uma.
bool lerLinhaRaio(const char* linha, uint16_t& minutoDoDia, uint8_t& km, uint32_t& energia);
void formatarLinhaRaio(char* saida, size_t tamanho, uint16_t minutoDoDia, uint8_t km, uint32_t energia);

}  // namespace bemtevi
