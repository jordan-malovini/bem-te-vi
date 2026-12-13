// BEM-TE-VI - detector de raios AS3935 no barramento I2C.
//
// AINDA NÃO TESTADO NA PLACA (a estação não foi montada). Escrito pela folha
// de dados do AS3935 (ams, rev. 1.x), com as contas em lib/Medidas/src/Raio.h.
//
// Ligação: VCC 3,3 V, GND, SDA 21 e SCL 9 (o mesmo barramento do BME280),
// IRQ no GPIO 5 (pinos.h). Nos módulos comuns (CJMCU-3935 e parecidos) os
// pinos A0 e A1 escolhem o endereço: 0x03 com os dois em 3,3 V (o normal),
// 0x02 ou 0x01. O firmware procura nos três. SI em 3,3 V escolhe I2C.
//
// Como funciona: a cada raio (ou interferência) o chip sobe o IRQ. 2 ms depois
// o registrador 0x03 diz o motivo; para raio, 0x07 traz a distância e 0x04 a
// 0x06 a energia. Ler o 0x03 apaga o aviso.
//
// Sem o fio do IRQ (PINO_RAIO_IRQ = -1) o chip é lido a cada 0,5 s.
// Sem o chip, nada acontece e ele é procurado de novo a cada minuto.

#include "detector_raio.h"

#include <Arduino.h>
#include <Wire.h>

#include "Raio.h"
#include "pinos.h"

namespace bemtevi {

constexpr uint8_t ENDERECOS[] = {0x03, 0x02, 0x01};
constexpr uint8_t REG_AFE = 0x00, REG_RUIDO = 0x01, REG_LIMIAR = 0x02, REG_INT = 0x03;
constexpr uint8_t REG_ENERGIA_L = 0x04, REG_DISTANCIA = 0x07, REG_SINTONIA = 0x08;
constexpr uint8_t REG_PRESET = 0x3C, REG_CALIBRAR = 0x3D, COMANDO = 0x96;
constexpr uint8_t AFE_EXTERIOR = 0x0E << 1, AFE_INTERIOR = 0x12 << 1;  // bits 5:1 do 0x00
constexpr uint8_t INT_RUIDO = 0x01, INT_INTERFERENCIA = 0x04, INT_RAIO = 0x08;
constexpr uint8_t MASCARA_INTERFERENCIA = 0x20;  // bit 5 do 0x03
constexpr uint32_t INTERVALO_PROCURA_MS = 60000, INTERVALO_SEM_IRQ_MS = 500;

static uint8_t endereco = 0;
static AjustesRaio ajustes;
static uint32_t ultimaProcuraMs = 0, ultimaLeituraMs = 0;
static volatile bool avisou = false;
static volatile uint32_t avisouMs = 0;

static void IRAM_ATTR isrRaio() {
  avisou = true;
  avisouMs = millis();
}

static int ler(uint8_t reg) {
  Wire.beginTransmission(endereco);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(endereco, static_cast<uint8_t>(1)) != 1) return -1;
  return Wire.read();
}

static bool escrever(uint8_t reg, uint8_t valor) {
  Wire.beginTransmission(endereco);
  Wire.write(reg);
  Wire.write(valor);
  return Wire.endTransmission() == 0;
}

static bool mudarBits(uint8_t reg, uint8_t mascara, uint8_t valor) {
  const int atual = ler(reg);
  if (atual < 0) return false;
  return escrever(reg, static_cast<uint8_t>((atual & ~mascara) | (valor & mascara)));
}

// Calibra o oscilador interno (RCO). Precisa ser feito a cada vez que liga.
static void calibrar() {
  escrever(REG_CALIBRAR, COMANDO);
  mudarBits(REG_SINTONIA, 0x20, 0x20);  // DISP_TRCO = 1
  delay(2);
  mudarBits(REG_SINTONIA, 0x20, 0x00);
}

void raioAplicar(const AjustesRaio& a) {
  ajustes = a;
  if (!endereco) return;
  escrever(REG_AFE, a.exterior ? AFE_EXTERIOR : AFE_INTERIOR);  // PWD = 0 (ligado)
  mudarBits(REG_RUIDO, 0x70, static_cast<uint8_t>((a.ruido & 0x07) << 4));
  mudarBits(REG_INT, MASCARA_INTERFERENCIA, a.mascarar ? MASCARA_INTERFERENCIA : 0);
  mudarBits(REG_SINTONIA, 0x0F, a.sintonia & 0x0F);
  calibrar();
}

static bool procurar() {
  ultimaProcuraMs = millis();
  for (uint8_t e : ENDERECOS) {
    endereco = e;
    Wire.beginTransmission(e);
    if (Wire.endTransmission() != 0) continue;
    escrever(REG_PRESET, COMANDO);  // volta tudo ao padrão de fábrica
    delay(2);
    // Depois do PRESET o 0x01 vale 0x22 e o 0x02 vale 0xC2: é mesmo um AS3935.
    if (ler(REG_RUIDO) == 0x22 && ler(REG_LIMIAR) == 0xC2) {
      raioAplicar(ajustes);
      ler(REG_INT);  // apaga algum aviso antigo
      avisou = false;
      return true;
    }
  }
  endereco = 0;
  return false;
}

void raioIniciar(const AjustesRaio& a) {
  ajustes = a;
  if (PINO_RAIO_IRQ >= 0) {
    pinMode(PINO_RAIO_IRQ, INPUT);  // o chip empurra o IRQ (alto ao avisar)
    attachInterrupt(digitalPinToInterrupt(PINO_RAIO_IRQ), isrRaio, RISING);
  }
  if (procurar()) Serial.printf("Raio: AS3935 em 0x%02X\r\n", endereco);
  else Serial.print("Raio: AS3935 nao encontrado\r\n");
}

EventoRaio raioTick(uint32_t agoraMs) {
  EventoRaio ev;
  if (!endereco) {
    if (agoraMs - ultimaProcuraMs >= INTERVALO_PROCURA_MS && procurar())
      Serial.printf("Raio: AS3935 em 0x%02X\r\n", endereco);
    return ev;
  }
  if (PINO_RAIO_IRQ >= 0) {
    if (!avisou || agoraMs - avisouMs < 2) return ev;  // o chip pede 2 ms antes de ler
    avisou = false;
  } else {
    if (agoraMs - ultimaLeituraMs < INTERVALO_SEM_IRQ_MS) return ev;
    ultimaLeituraMs = agoraMs;
  }
  const int motivo = ler(REG_INT);
  if (motivo < 0) {  // sumiu do barramento
    endereco = 0;
    ultimaProcuraMs = agoraMs;
    return ev;
  }
  switch (motivo & 0x0F) {
    case INT_RAIO: {
      ev.tipo = TipoRaio::Raio;
      const int d = ler(REG_DISTANCIA);
      ev.km = d < 0 ? 0 : kmDoAs3935(static_cast<uint8_t>(d));
      const int e0 = ler(REG_ENERGIA_L), e1 = ler(REG_ENERGIA_L + 1), e2 = ler(REG_ENERGIA_L + 2);
      if (e0 >= 0 && e1 >= 0 && e2 >= 0)
        ev.energia = energiaDoAs3935(static_cast<uint8_t>(e0), static_cast<uint8_t>(e1), static_cast<uint8_t>(e2));
      break;
    }
    case INT_INTERFERENCIA: ev.tipo = TipoRaio::Interferencia; break;
    case INT_RUIDO: ev.tipo = TipoRaio::RuidoAlto; break;
    default: break;
  }
  return ev;
}

bool raioPresente() { return endereco != 0; }
uint8_t raioEndereco() { return endereco; }

}  // namespace bemtevi
