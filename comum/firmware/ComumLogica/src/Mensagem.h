// COMUM - mensagem de rádio do ecossistema (proposta).
//
// Todos os módulos falam a mesma mensagem de 16 bytes, pelo ESP-NOW ou pelo
// LoRa: o cabeçalho diz de quem veio e o tipo diz como ler os 8 bytes de dados.
// O tipo 1 (leitura de solo) é o mesmo da proposta do João-de-Barro
// (docs/comunicacao-sabia.md), para não mudar nada no que já foi pensado.
//
//  byte  campo
//  0     versão (1)
//  1     tipo (TipoMensagem)
//  2-3   ID do módulo que mandou
//  4-5   número da mensagem (descarta repetidas)
//  6-7   idade da medição, em segundos (reenvio atrasado)
//  8-15  dados, conforme o tipo
// Números inteiros, byte menos significativo primeiro.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace comum {

constexpr uint8_t VERSAO_MENSAGEM = 1;
constexpr size_t TAMANHO_MENSAGEM = 16;
constexpr uint16_t SEM_VALOR = 0xFFFF;

enum class TipoMensagem : uint8_t {
  Solo = 1,        // João-de-Barro: umidade
  Pareamento = 2,  // pedido para entrar na rede do Ninho
  Clima = 3,       // Bem-te-vi: temperatura, umidade, pressão, chuva
  Vento = 4,       // Bem-te-vi: vento e raio
  Rega = 5,        // Sabiá Lite: estado dos setores
  Ordem = 6,       // Ninho -> módulo: hora certa e pedidos
};

struct Cabecalho {
  TipoMensagem tipo;
  uint16_t id;
  uint16_t numero;
  uint16_t idade_s;
};

// Solo (igual à proposta do João-de-Barro)
struct DadosSolo {
  uint16_t umidade1_x10;  // % x 10 (0 a 1000)
  uint16_t umidade2_x10;  // SEM_VALOR = sem segundo sensor
  uint16_t bateria_mV;
  uint8_t estado;         // 0 encharcado, 1 ideal, 2 atenção, 3 crítico
  uint8_t avisos;         // bit 0 sem calibrar, bit 1 bateria fraca, bit 2 sensor com defeito
};

struct DadosClima {
  int16_t temperatura_x10;  // °C x 10
  uint16_t umidade_x10;     // % x 10
  uint16_t pressao_x10;     // hPa x 10
  uint16_t chuva_x10;       // mm x 10 desde a meia-noite
};

struct DadosVento {
  uint16_t vento_x10;    // m/s x 10 (média)
  uint16_t rajada_x10;   // m/s x 10
  uint16_t direcao;      // graus (0 = norte), SEM_VALOR = sem biruta
  uint8_t raio_km;       // raio mais perto (0 = nenhum)
  uint8_t raios;         // raios desde a última mensagem
};

struct DadosRega {
  uint8_t setor;          // setor regando (0 = nenhum)
  uint8_t bomba;          // 1 = ligada
  uint16_t restante_s;    // do setor atual
  uint16_t fila;          // bit n-1 = setor n na fila (até 16)
  uint16_t avisos;        // bit 0 sem relógio, bit 1 pausa por chuva
};

void montarCabecalho(uint8_t* m, const Cabecalho& c);
bool lerCabecalho(const uint8_t* m, size_t tamanho, Cabecalho& c);  // false = versão ou tamanho errado

void montarSolo(uint8_t* m, const Cabecalho& c, const DadosSolo& d);
void montarClima(uint8_t* m, const Cabecalho& c, const DadosClima& d);
void montarVento(uint8_t* m, const Cabecalho& c, const DadosVento& d);
void montarRega(uint8_t* m, const Cabecalho& c, const DadosRega& d);
DadosSolo lerSolo(const uint8_t* m);
DadosClima lerClima(const uint8_t* m);
DadosVento lerVento(const uint8_t* m);
DadosRega lerRega(const uint8_t* m);

}  // namespace comum
