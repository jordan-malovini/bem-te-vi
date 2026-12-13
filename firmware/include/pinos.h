// BEM-TE-VI - pinos (ESP32-S3, a mesma placa do Sabiá, do Ninho e do Sabiá Lite).
// I2C, pluviômetro e anemômetro nos MESMOS pinos do Sabiá: a fiação da
// estação é a mesma. Ainda não testado na placa.
#pragma once

#include <stdint.h>

constexpr uint8_t PINO_SDA = 21;          // BME280/BMP280, VEML7700 e AS3935 (raio) no I2C (igual ao Sabiá)
constexpr uint8_t PINO_SCL = 9;
constexpr uint8_t PINO_PLUVIOMETRO = 14;  // reed do pluviômetro, ao GND (pull-up interno), igual ao Sabiá
constexpr uint8_t PINO_ANEMOMETRO = 13;   // reed do anemômetro, ao GND (pull-up interno), igual ao Sabiá
constexpr int8_t PINO_BIRUTA = 4;         // direção do vento (analógico, ADC1); -1 = sem biruta
constexpr int8_t PINO_RAIO_IRQ = 5;       // IRQ do AS3935 (sobe a cada raio); -1 = sem fio, lê o chip a cada 0,5 s

// Cartão microSD (OPCIONAL, SPI próprio): os mesmos pinos do Sabiá. Sem
// cartão, o registro fica na memória da placa.
constexpr uint8_t PINO_SD_CS = 38;
constexpr uint8_t PINO_SD_SCK = 39;
constexpr uint8_t PINO_SD_MISO = 40;
constexpr uint8_t PINO_SD_MOSI = 41;

// LoRa 915 MHz (SPI, barramento só do rádio). Padrão do firmware; dá para trocar em Ajustes > Rádio LoRa.
constexpr int8_t PINO_LORA_SCK = 12;
constexpr int8_t PINO_LORA_MISO = 15;
constexpr int8_t PINO_LORA_MOSI = 11;
constexpr int8_t PINO_LORA_CS = 10;
constexpr int8_t PINO_LORA_RESET = 16;
constexpr int8_t PINO_LORA_DIO1 = 17;
constexpr int8_t PINO_LORA_BUSY = 18;

// Energia solar (OPCIONAL, docs/hardware.md): tensão da bateria e do painel pelos divisores, em ADC1.
// Reservados; o firmware ainda não lê.
constexpr int8_t PINO_BATERIA = 6;  // divisor 100k + 100k
constexpr int8_t PINO_PAINEL = 7;   // divisor 200k + 100k
