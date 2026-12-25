#include "Texto.h"

#include <string.h>

namespace comum {

bool tokenIgual(const char* a, const char* b) {
  if (!a || !b || !a[0]) return false;
  const size_t na = strlen(a), nb = strlen(b);
  unsigned char dif = na != nb;
  for (size_t i = 0; i < na; i++) dif |= static_cast<unsigned char>(a[i] ^ (i < nb ? b[i] : 0));
  return dif == 0;
}

// Letras acentuadas (UTF-8, 0xC3 + byte) viram a letra sem acento.
static char semAcento(unsigned char b) {
  static const char* const DE = "\x80\x81\x82\x83\x84\x87\x88\x89\x8a\x8b\x8c\x8d\x8e\x8f\x91\x92\x93\x94\x95\x96\x99\x9a\x9b\x9c";
  static const char* const PARA = "AAAAACEEEEIIIINOOOOOUUUU";
  const bool minuscula = b >= 0xA0;
  const unsigned char base = minuscula ? b - 0x20 : b;
  for (size_t i = 0; DE[i]; i++)
    if (static_cast<unsigned char>(DE[i]) == base) return minuscula ? PARA[i] + 32 : PARA[i];
  return 0;
}

void nomeDaRede(char* destino, size_t tamanho, const char* prefixo, const char* nome) {
  if (!tamanho) return;
  size_t n = 0;
  // O nome de uma rede Wi-Fi tem no máximo 32 letras: acima disso o ESP nem liga a rede.
  const size_t limite = tamanho - 1 < 32 ? tamanho - 1 : 32;
  auto por = [&](char c) { if (n < limite) destino[n++] = c; };
  for (const char* p = prefixo; p && *p; p++) por(*p);
  bool primeiro = true;
  for (const char* p = nome; p && *p; p++) {
    unsigned char c = static_cast<unsigned char>(*p);
    if (c == 0xC3 && p[1]) {
      c = static_cast<unsigned char>(semAcento(static_cast<unsigned char>(*++p)));
      if (!c) continue;
    }
    const bool letra = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    if (c == ' ' || letra) {
      if (primeiro) { por('-'); primeiro = false; }
      por(c == ' ' ? '-' : static_cast<char>(c));
    }
  }
  destino[n] = 0;
}

bool copiarTexto(char* destino, size_t tamanho, const char* origem) {
  if (!tamanho) return false;
  if (!origem) origem = "";
  const size_t n = strlen(origem);
  const size_t k = n < tamanho - 1 ? n : tamanho - 1;
  memcpy(destino, origem, k);
  destino[k] = 0;
  return k == n;
}

}  // namespace comum
