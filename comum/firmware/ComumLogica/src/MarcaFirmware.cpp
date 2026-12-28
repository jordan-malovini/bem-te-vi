#include "MarcaFirmware.h"

#include <string.h>

namespace comum {

LeitorDeMarca::LeitorDeMarca(const char* minha) : minha_(minha) {
  const char* p = strchr(minha, ':');
  prefixo_ = p ? static_cast<size_t>(p - minha) + 1 : strlen(minha);
}

void LeitorDeMarca::reiniciar() {
  casados_ = n_ = 0;
  outro_[0] = 0;
}

void LeitorDeMarca::alimentar(const uint8_t* dados, size_t n) {
  for (size_t i = 0; i < n && !outro_[0]; i++) {
    const char c = static_cast<char>(dados[i]);
    if (casados_ < prefixo_) {
      if (c == minha_[casados_]) casados_++;
      else casados_ = c == minha_[0] ? 1 : 0;
      continue;
    }
    const bool doNome = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
    if (doNome && n_ + 1 < sizeof(nome_)) {
      nome_[n_++] = c;
      continue;
    }
    if (c == ';' && n_) {
      nome_[n_] = 0;
      const char* meu = minha_ + prefixo_;
      if (strncmp(meu, nome_, n_) != 0 || meu[n_] != ';') memcpy(outro_, nome_, n_ + 1);
    }
    casados_ = c == minha_[0] ? 1 : 0;
    n_ = 0;
  }
}

}  // namespace comum
