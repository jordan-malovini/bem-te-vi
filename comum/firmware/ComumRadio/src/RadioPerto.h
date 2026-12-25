// COMUM - ESP-NOW ("rádio de perto"): o rádio Wi-Fi que todo ESP32 já tem, sem peça extra.
// As mensagens são as mesmas do LoRa e vão para todos; quem recebe confere o destino.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace comum {

// Manda para todos pela interface do Wi-Fi que estiver ligada (rede própria, Wi-Fi da casa ou
// as duas). O ESP-NOW já precisa estar iniciado (esp_now_init). false = não saiu.
bool pertoEnviar(const uint8_t* mensagem, size_t tamanho);

}  // namespace comum
