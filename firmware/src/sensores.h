// BEM-TE-VI - sensores de clima no I2C (código vindo do Sabiá, src/sensores.cpp).
#pragma once

#include <math.h>
#include <stdint.h>

namespace bemtevi {

struct Leitura {
  float tempC = NAN, umidadePct = NAN, pressaoHpa = NAN, lux = NAN;
};

void sensoresIniciar();
void sensoresVarrerI2c();                       // lista quem responde no barramento (comando "i2c")
bool sensoresTick(uint32_t agoraMs, float ajusteTempC);  // true quando fez uma leitura nova
const Leitura& sensoresLeitura();               // última leitura; NAN no que não há
const char* sensoresNomeClima();                // "BME280", "BMP280" ou nullptr sem sensor
bool sensoresTemLuz();                          // VEML7700 respondendo

}  // namespace bemtevi
