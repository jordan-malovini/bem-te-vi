// COMUM - parâmetros do LoRa do ecossistema (iguais em todos os módulos).
//
// 915 MHz (faixa livre no Brasil, 915 a 928 MHz), mesma mensagem de 16 bytes
// do ESP-NOW (Mensagem.h). SF9 e 125 kHz: alcance bom no campo e ~0,2 s no ar
// por mensagem. Módulo de rádio SX1262 (pinos em include/pinos.h de cada módulo).
#pragma once

#include <stdint.h>

namespace comum {

constexpr float LORA_FREQUENCIA_MHZ = 915.0f;
constexpr float LORA_BANDA_KHZ = 125.0f;
constexpr uint8_t LORA_SF = 9;
constexpr uint8_t LORA_CR = 7;          // 4/7
constexpr uint8_t LORA_PALAVRA = 0x12;  // rede privada (não conversa com LoRaWAN)
constexpr int8_t LORA_POTENCIA_DBM = 17;
constexpr uint16_t LORA_PREAMBULO = 8;

}  // namespace comum
