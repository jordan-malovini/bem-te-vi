// BEM-TE-VI - registro do clima, histórico e envio ao Drive (src/registro.cpp).
#pragma once

#include <ArduinoJson.h>
#include <WebServer.h>

#include "Registro.h"  // do Sabiá (lib/Irrigacao): formato das linhas e do resumo

namespace bemtevi {

void registroIniciar();
void registroTick(uint32_t pulsosChuva, float mmPorBasculada);  // no loop
void registroLeitura(const sabia::Leitura& leitura);           // a cada leitura dos sensores
float registroChuvaHojeMm();
void registroEstado(JsonObject e);
void registroHistorico(const char* serie, uint32_t desde, uint32_t ate, JsonArray pontos);
void registroRotas(WebServer& s);
const char* registroEnviarNuvem();  // nullptr se enviou, ou o erro

}  // namespace bemtevi
