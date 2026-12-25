#include "RadioPerto.h"

#include <WiFi.h>
#include <esp_now.h>
#include <string.h>

namespace comum {

bool pertoEnviar(const uint8_t* mensagem, size_t tamanho) {
  static const uint8_t TODOS[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  const wifi_mode_t modo = WiFi.getMode();
  if (modo == WIFI_MODE_NULL) return false;  // Wi-Fi desligado
  // O ESP-NOW recusa o envio se o destino estiver preso a uma interface desligada.
  const wifi_interface_t certa = (modo & WIFI_MODE_STA) ? WIFI_IF_STA : WIFI_IF_AP;
  esp_now_peer_info_t p = {};
  if (esp_now_get_peer(TODOS, &p) != ESP_OK) {
    memcpy(p.peer_addr, TODOS, 6);
    p.ifidx = certa;
    if (esp_now_add_peer(&p) != ESP_OK) return false;
  } else if (p.ifidx != certa) {
    p.ifidx = certa;
    if (esp_now_mod_peer(&p) != ESP_OK) return false;
  }
  return esp_now_send(TODOS, mensagem, tamanho) == ESP_OK;
}

}  // namespace comum
