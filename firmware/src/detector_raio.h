// BEM-TE-VI - detector de raios AS3935 no I2C (src/detector_raio.cpp).
#pragma once

#include <stdint.h>

namespace bemtevi {

struct AjustesRaio {
  bool exterior = true;    // ganho do chip: fora de casa (true) ou dentro (false)
  uint8_t ruido = 2;       // nível de ruído aceito, 0 a 7 (sobe se der "ruído alto" sempre)
  uint8_t sintonia = 0;    // capacitor de sintonia da antena, 0 a 15 (vem na etiqueta do módulo)
  bool mascarar = false;   // true: o chip não avisa interferência (só raio)
};

enum class TipoRaio : uint8_t { Nada, Raio, Interferencia, RuidoAlto };

struct EventoRaio {
  TipoRaio tipo = TipoRaio::Nada;
  uint8_t km = 0;        // 1 = em cima; 0 = fora do alcance (mais de 40 km)
  uint32_t energia = 0;  // número relativo, sem unidade
};

void raioIniciar(const AjustesRaio& a);
void raioAplicar(const AjustesRaio& a);  // depois de mudar em Ajustes
EventoRaio raioTick(uint32_t agoraMs);    // no loop; devolve o que o chip avisou
bool raioPresente();
uint8_t raioEndereco();                   // 0 = não achado

}  // namespace bemtevi
