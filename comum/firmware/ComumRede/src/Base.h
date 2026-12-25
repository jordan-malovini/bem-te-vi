// COMUM - base de rede e página de todos os módulos (ESP32).
//
// Faz o que todo módulo precisa e era igual no Sabiá e no João-de-Barro:
//  - rede própria "<Prefixo>-<nome>" (portal cativo) e, se configurado, Wi-Fi
//    da casa junto, com http://<mdns>.local;
//  - página embutida (montada por montar_pagina.py);
//  - senha dos Ajustes com sessão lembrada no celular (token na NVS);
//  - ajustes comuns (ConfigBase) guardados na NVS;
//  - hora pelo celular e pela internet (NTP);
//  - atualizar o firmware pelo Wi-Fi;
//  - reiniciar.
// Cada módulo acrescenta o seu pelos Ganchos.
//
// Endereços comuns (JSON, token no cabeçalho X-Token):
//   GET  /                 página
//   GET  /api/estado       versão, hora, rede, nuvem + campos do módulo
//   POST /api/hora         {"agora": s, "fuso_min": -180} (sem senha só acerta placa sem hora ou desvio de até 15 min)
//   POST /api/entrar       {"senha": "..."} -> {"token": "..."}
//   GET  /api/config       (token) ajustes comuns + do módulo
//   POST /api/config       (token) grava
//   POST /api/reiniciar    (token)
//   POST /api/atualizar    (token) firmware novo (app .bin, multipart); recusa o de outro módulo
//   GET  /api/historico    ?serie=&desde=&ate=  (se o módulo tiver histórico)
//   POST /api/nuvem        (token) envia ao Drive agora (se o módulo tiver)
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>

#include "ConfigBase.h"

namespace comum {

struct Ganchos {
  const char* versao = "0.1";
  // Acrescenta os campos do módulo em /api/estado (ex.: "solo", "clima", "rega").
  void (*estado)(JsonObject e) = nullptr;
  // Acrescenta os ajustes do módulo em GET /api/config.
  void (*lerAjustes)(JsonObject c) = nullptr;
  // Confere e grava os ajustes do módulo. Devolve nullptr se gravou, ou o erro.
  const char* (*gravarAjustes)(JsonVariantConst c) = nullptr;
  // Endereços próprios do módulo (ex.: /api/rega). Use autorizado() nos que mudam algo.
  void (*rotas)(WebServer& s) = nullptr;
  // /api/historico: pontos [tempo, valor] da série pedida.
  void (*historico)(const char* serie, uint32_t desde, uint32_t ate, JsonArray pontos) = nullptr;
  // /api/nuvem e envio automático. Devolve nullptr se enviou, ou o erro.
  const char* (*enviarNuvem)() = nullptr;
};

void iniciar(const Ganchos& g);  // no setup(), depois do Serial
void atender();                  // no loop()

// Para os endereços próprios do módulo
WebServer& servidor();
// Ajustes deste módulo: ler (sem as senhas) e aplicar, iguais à página e ao rádio.
void lerConfig(JsonDocument& doc);
const char* aplicarConfig(JsonVariantConst doc, bool* senhaNova = nullptr);  // nullptr = gravou
// O começo de um app .bin (4 bytes): foi compilado para um tamanho de memória que serve nesta placa?
bool imagemServeNestaPlaca(const uint8_t* cabecalho);
bool autorizado();  // responde 401 sozinho se não estiver (vale X-Token ou o cookie <chave>_token)
bool autorizadoSemResponder();  // o mesmo, sem responder nada
bool lerCorpo(JsonDocument& doc);
// Para o script único do Drive (comum/drive/Sitio.gs) saber de quem é o envio: "&modulo=<tipo>&nome=<nome>"
String identificacaoNuvem(const char* tipo);
void responderJson(int codigo, const JsonDocument& doc);
void responderOk();
void erro(int codigo, const char* mensagem);

const ConfigBase& config();
bool casaConectada();
bool horaValida();
uint32_t agora();  // segundos desde 1970 (UTC)

}  // namespace comum
