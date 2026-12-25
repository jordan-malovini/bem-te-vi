// COMUM - pequenas funções de texto usadas por todos os módulos (testáveis no computador).
#pragma once

#include <stddef.h>

namespace comum {

// Compara dois tokens sem parar no primeiro caractere diferente (não dá pista
// de quantos caracteres acertou). Vazio nunca vale.
bool tokenIgual(const char* a, const char* b);

// Nome da rede própria: "<prefixo>-<nome>", espaços viram "-", letras acentuadas
// perdem o acento e símbolos saem, no máximo 32 caracteres (o limite do Wi-Fi) ou tamanho-1. Ex.: "Ninho" + "Casa Sede" = "Ninho-Casa-Sede".
void nomeDaRede(char* destino, size_t tamanho, const char* prefixo, const char* nome);

// Copia com limite e sempre termina com zero. Devolve false se cortou.
bool copiarTexto(char* destino, size_t tamanho, const char* origem);

}  // namespace comum
