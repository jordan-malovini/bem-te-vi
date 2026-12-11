// BEM-TE-VI - pinos (ESP32-C6). Ainda não testado na placa.
#pragma once

#include <stdint.h>

constexpr uint8_t PINO_SDA = 6;           // BME280, VEML7700 e AS3935 (raio) no I2C
constexpr uint8_t PINO_SCL = 7;
constexpr uint8_t PINO_PLUVIOMETRO = 4;   // reed do pluviômetro, ao GND (pull-up interno)
constexpr uint8_t PINO_ANEMOMETRO = 5;    // reed do anemômetro, ao GND (pull-up interno)
constexpr int8_t PINO_BIRUTA = 2;         // direção do vento (analógico); -1 = sem biruta

// LoRa 915 MHz (SPI). Ainda sem uso no firmware.
constexpr int8_t PINO_LORA_SCK = 21;
constexpr int8_t PINO_LORA_MISO = 20;
constexpr int8_t PINO_LORA_MOSI = 19;
constexpr int8_t PINO_LORA_CS = 18;
constexpr int8_t PINO_LORA_RESET = 15;
constexpr int8_t PINO_LORA_DIO1 = 23;
constexpr int8_t PINO_LORA_BUSY = 22;
