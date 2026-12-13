// COMUM - o lado do módulo nos ajustes pelo rádio (Ajustes.h), para quem usa a base comum.
//
// O módulo chama ajustesRadioReceber() com cada mensagem de rádio que chega (ESP-NOW ou
// LoRa) e passa como mandar a função que manda pelo mesmo rádio. Ele:
//   - Ordem EnviarAjustes para ele: manda os ajustes atuais (lerConfig) em pedaços;
//   - pedaço de ajustes para ele: junta, confere e aplica (aplicarConfig), confirmando cada um;
//   - confirmação vinda do Ninho: manda o próximo pedaço.
// Quem dorme (João-de-Barro) deve ficar acordado enquanto ajustesRadioOcupado() for true.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace comum {

using MandarRadio = void (*)(const uint8_t* m, size_t n);

void ajustesRadioIniciar(uint16_t meu_id, MandarRadio mandar);
bool ajustesRadioReceber(const uint8_t* m, size_t n);  // true = era de ajustes (ou ordem de enviar)
void ajustesRadioTick();                                // no loop: repete o pedaço sem confirmação
bool ajustesRadioOcupado();                             // recebendo ou mandando ajustes agora

}  // namespace comum
