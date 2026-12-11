// COMUM - ajustes que todo módulo tem (nome, senhas, Wi-Fi da casa, hora e nuvem).
// Os ajustes próprios de cada módulo ficam no módulo, guardados à parte.
#pragma once

#include <stdint.h>

namespace comum {

struct ConfigBase {
  char nome[32] = "";
  char senha_ajustes[24] = "";  // tela de Ajustes (mínimo 4)
  char senha_wifi[64] = "";     // rede própria (mínimo 8)
  char casa_nome[33] = "";      // Wi-Fi da casa (vazio = não usa)
  char casa_senha[65] = "";
  bool ap_sempre = true;        // rede própria ligada junto com a da casa
  bool ntp = true;              // acertar a hora pela internet
  int16_t fuso_min = -180;      // Brasília
  bool nuvem = false;           // enviar ao Google Drive
  char nuvem_url[192] = "";     // endereço do Apps Script (.../exec)
  uint16_t nuvem_min = 360;     // de quanto em quanto tempo enviar
};

// Confere os valores. Devolve nullptr se estiver tudo certo, ou a mensagem de erro
// (sem acento, porque vai para a página pelo JSON e para o monitor serial).
const char* validarConfigBase(const ConfigBase& c);

}  // namespace comum
