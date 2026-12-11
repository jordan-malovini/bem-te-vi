#include "ConfigBase.h"

#include <string.h>

namespace comum {

const char* validarConfigBase(const ConfigBase& c) {
  if (!c.nome[0]) return "informe o nome";
  if (strlen(c.senha_ajustes) < 4) return "senha da pagina com no minimo 4 caracteres";
  if (strlen(c.senha_wifi) < 8) return "senha da rede propria com no minimo 8 caracteres";
  if (c.fuso_min < -720 || c.fuso_min > 840) return "fuso horario invalido";
  if (c.nuvem && strncmp(c.nuvem_url, "https://", 8) != 0) return "informe o endereco do Apps Script (https://...)";
  if (c.nuvem_min < 6 || c.nuvem_min > 10080) return "envio a cada 0,1 a 168 horas";
  return nullptr;
}

}  // namespace comum
