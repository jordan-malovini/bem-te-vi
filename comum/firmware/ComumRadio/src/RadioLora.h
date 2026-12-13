// COMUM - rádio LoRa (SX1262) de todos os módulos, opcional.
//
// O mesmo código no Ninho, no Bem-te-vi, no Sabiá Lite e no João-de-Barro. Os pinos ficam nos
// ajustes de cada módulo (Ajustes > Rádio LoRa), com o padrão da placa de cada um: dá para ligar
// o módulo de rádio em outros pinos sem recompilar. Vale depois de reiniciar.
//
// Sem o módulo de rádio (ou desligado nos ajustes), loraIniciar() devolve false e o módulo segue
// com ESP-NOW e Wi-Fi, como antes; a página mostra "não encontrado".
//
// A mensagem é a mesma do ESP-NOW (ComumLogica/src/Mensagem.h, 16 bytes; pedaços de ajustes até
// PEDACO_MENSAGEM_MAX). Os parâmetros do rádio são os de ComumLogica/src/Lora.h, iguais em todos.
#pragma once

#include <ArduinoJson.h>
#include <stddef.h>
#include <stdint.h>

namespace comum {

struct PinosLora {
  int8_t sck = -1, miso = -1, mosi = -1, cs = -1, dio1 = -1, reset = -1, busy = -1;
  bool ligado = true;  // false: nem procura o rádio
};

// Liga o rádio com os pinos gravados nos ajustes (ou `padrao`, na primeira vez). false = sem rádio.
bool loraIniciar(const PinosLora& padrao);
bool loraLigado();
// No loop: entrega cada mensagem que chegou.
void loraAtender(void (*aoReceber)(const uint8_t* m, size_t n));
bool loraEnviar(const uint8_t* m, size_t n);
// Escuta por até `ms` (João-de-Barro: a resposta do Ninho logo depois de mandar a leitura).
void loraEscutar(uint32_t ms, void (*aoReceber)(const uint8_t* m, size_t n));
void loraDormir();  // antes do deep sleep: o rádio também dorme (microamperes)

// Página: e["lora"] = {ligado, encontrado, recebidas, enviadas, rssi, snr}
void loraEstado(JsonObject e);
// Ajustes, no mesmo nível dos outros: lora_ligado, lora_sck, lora_miso, lora_mosi, lora_cs, lora_dio1,
// lora_reset, lora_busy (-1 = sem ligação)
void loraLerConfig(JsonObject cfg);
// Grava os ajustes do rádio (vale ao reiniciar). nullptr = gravou (ou não vieram); senão, o motivo.
const char* loraAplicarConfig(JsonVariantConst cfg);

}  // namespace comum
