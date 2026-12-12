// BEM-TE-VI - estação meteorológica do ecossistema.
//
// A parte da estação vem do Sabiá, onde já funciona na placa:
//   - BME280 ou BMP280 (acha sozinho qual é) e VEML7700 (luz): src/sensores.cpp
//   - anemômetro: média de 2 min e rajada de 3 s nos últimos 10 min (JanelaVento)
//   - pluviômetro: um pulso por basculada, com filtro de repique de 80 ms
// O registro (um arquivo por dia na memória da placa), o histórico dos
// gráficos, a planilha CSV e o envio ao Google Drive também são do Sabiá:
// src/registro.cpp. A estação funciona sozinha, sem o Ninho; a cada minuto
// também manda clima e vento por ESP-NOW para quem estiver ouvindo. Próximos passos: raio (AS3935), biruta, LoRa, energia solar e dormir
// entre leituras.
//
// Monitor serial (115200): "i2c" lista quem responde no barramento.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>

#include "Base.h"
#include "Medidas.h"
#include "Mensagem.h"
#include "pinos.h"
#include "registro.h"
#include "sensores.h"

// Pluviômetro (igual ao Sabiá): cada basculada fecha o reed e gera um pulso.
static volatile uint32_t pulsosChuva = 0, ultimoChuvaMs = 0;
static void IRAM_ATTR isrChuva() {
  const uint32_t t = millis();
  if (t - ultimoChuvaMs < 80) return;  // filtro de repique do reed
  ultimoChuvaMs = t;
  pulsosChuva = pulsosChuva + 1;
}

// Anemômetro (igual ao Sabiá): um pulso por volta.
static constexpr uint32_t REPIQUE_VENTO_US = 5000;  // pulsos mais próximos que isso são repique do reed
static volatile uint32_t pulsosVento = 0, ultimoVentoUs = 0;
static void IRAM_ATTR isrVento() {
  const uint32_t t = micros();
  if (t - ultimoVentoUs < REPIQUE_VENTO_US) return;
  ultimoVentoUs = t;
  pulsosVento = pulsosVento + 1;
}

// Calibração (Ajustes > Estação), gravada na placa.
static bemtevi::Calibracao cal;
static void lerCalibracao() {
  Preferences p;
  p.begin("estacao", true);
  cal.mmPorBasculada = p.getFloat("mm", cal.mmPorBasculada);
  cal.ventoMsPorHz = p.getFloat("vento", cal.ventoMsPorHz);
  cal.ajusteTempC = p.getFloat("temp", cal.ajusteTempC);
  p.end();
  if (bemtevi::validarCalibracao(cal)) cal = bemtevi::Calibracao{};
}
static void lerAjustes(JsonObject c) {
  c["mm_por_basculada"] = cal.mmPorBasculada;
  c["vento_ms_por_hz"] = cal.ventoMsPorHz;
  c["ajuste_temp_c"] = cal.ajusteTempC;
}
static const char* gravarAjustes(JsonVariantConst c) {
  bemtevi::Calibracao nova = cal;
  if (c["mm_por_basculada"].is<float>()) nova.mmPorBasculada = c["mm_por_basculada"];
  if (c["vento_ms_por_hz"].is<float>()) nova.ventoMsPorHz = c["vento_ms_por_hz"];
  if (c["ajuste_temp_c"].is<float>()) nova.ajusteTempC = c["ajuste_temp_c"];
  if (const char* e = bemtevi::validarCalibracao(nova)) return e;
  Preferences p;
  p.begin("estacao", false);
  p.putFloat("mm", nova.mmPorBasculada);
  p.putFloat("vento", nova.ventoMsPorHz);
  p.putFloat("temp", nova.ajusteTempC);
  p.end();
  cal = nova;
  return nullptr;
}

static bemtevi::JanelaVento janelaVento;
static float temperatura = NAN, umidade = NAN, pressao = NAN, luz = NAN;
static float vento = NAN, rajada = NAN, chuvaHoje = 0;
static bemtevi::ChuvaDoDia chuvaDoDia;
static uint32_t medidoEm = 0;

// A cada leitura nova dos sensores (a cada 10 s, como no Sabiá).
static void medir() {
  const bemtevi::Leitura& l = bemtevi::sensoresLeitura();
  // O filtro devolve NAN numa leitura descartada: fica a anterior.
  if (!isnan(l.tempC) || !bemtevi::sensoresNomeClima()) temperatura = l.tempC;
  if (!isnan(l.umidadePct) || !bemtevi::sensoresNomeClima()) umidade = l.umidadePct;
  if (!isnan(l.pressaoHpa) || !bemtevi::sensoresNomeClima()) pressao = l.pressaoHpa;
  luz = l.lux;
  const int32_t local = static_cast<int32_t>(comum::agora()) + comum::config().fuso_min * 60;
  const float chuvaSemHora = chuvaDoDia.atualizar(pulsosChuva, static_cast<uint32_t>(local / 86400), cal.mmPorBasculada);
  chuvaHoje = comum::horaValida() ? bemtevi::registroChuvaHojeMm() : chuvaSemHora;
  vento = janelaVento.mediaMs(cal.ventoMsPorHz);
  rajada = janelaVento.rajadaMs(cal.ventoMsPorHz);
  sabia::Leitura r;  // vai para o registro (média do intervalo, máxima e mínima)
  r.tempC = l.tempC;
  r.umidadePct = l.umidadePct;
  r.pressaoHpa = l.pressaoHpa;
  r.lux = l.lux;
  r.ventoMs = vento;
  r.rajadaMs = rajada;
  bemtevi::registroLeitura(r);
  medidoEm = comum::agora();
}

static void preencherEstado(JsonObject e) {
  JsonObject c = e["clima"].to<JsonObject>();
  if (!isnan(temperatura)) c["temperatura"] = temperatura;
  if (!isnan(umidade)) c["umidade"] = umidade;
  if (!isnan(pressao)) c["pressao"] = pressao;
  if (!isnan(luz)) c["luz"] = luz;
  c["chuva_hoje_mm"] = chuvaHoje;
  if (!isnan(vento)) c["vento_ms"] = vento;
  if (!isnan(rajada)) c["rajada_ms"] = rajada;
  if (const char* nome = bemtevi::sensoresNomeClima()) c["sensor"] = nome;
  c["tempo"] = medidoEm;
  bemtevi::registroEstado(e);
}

// Para o Ninho (ESP-NOW, para todos que estiverem ouvindo)
static const uint8_t TODOS[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static bool radioPronto = false;
static uint16_t numeroMensagem = 0;

static void iniciarRadio() {
  if (esp_now_init() != ESP_OK) return;
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, TODOS, 6);
  p.channel = 0;
  p.ifidx = WIFI_IF_AP;
  radioPronto = esp_now_add_peer(&p) == ESP_OK;
}

static void avisarNinho() {
  if (!radioPronto) return;
  uint8_t m[comum::TAMANHO_MENSAGEM];
  comum::DadosClima c{};
  c.temperatura_x10 = isnan(temperatura) ? 0 : static_cast<int16_t>(lroundf(temperatura * 10));
  c.umidade_x10 = isnan(umidade) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(umidade * 10));
  c.pressao_x10 = isnan(pressao) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(pressao * 10));
  c.chuva_x10 = static_cast<uint16_t>(lroundf(chuvaHoje * 10));
  comum::montarClima(m, comum::Cabecalho{comum::TipoMensagem::Clima, 1, ++numeroMensagem, 0}, c);
  esp_now_send(TODOS, m, sizeof(m));
  comum::DadosVento v{isnan(vento) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(vento * 10)),
                      isnan(rajada) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(rajada * 10)),
                      comum::SEM_VALOR, 0, 0};
  comum::montarVento(m, comum::Cabecalho{comum::TipoMensagem::Vento, 1, numeroMensagem, 0}, v);
  esp_now_send(TODOS, m, sizeof(m));
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[bem-te-vi] iniciando");
  Wire.begin(PINO_SDA, PINO_SCL);
  bemtevi::sensoresIniciar();
  bemtevi::registroIniciar();
  lerCalibracao();
  pinMode(PINO_PLUVIOMETRO, INPUT_PULLUP);
  pinMode(PINO_ANEMOMETRO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PINO_PLUVIOMETRO), isrChuva, FALLING);
  attachInterrupt(digitalPinToInterrupt(PINO_ANEMOMETRO), isrVento, FALLING);
  comum::Ganchos g;
  g.versao = "0.1";
  g.estado = preencherEstado;
  g.historico = bemtevi::registroHistorico;
  g.rotas = bemtevi::registroRotas;
  g.enviarNuvem = bemtevi::registroEnviarNuvem;
  g.lerAjustes = lerAjustes;
  g.gravarAjustes = gravarAjustes;
  comum::iniciar(g);
  iniciarRadio();
  medir();
}

static void comandoSerial() {
  static String linha;
  while (Serial.available()) {
    const char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (linha.length() < 40) linha += ch; continue; }
    linha.trim();
    if (linha == "i2c") bemtevi::sensoresVarrerI2c();
    else if (linha.length()) Serial.println("comandos: i2c");
    linha = "";
  }
}

void loop() {
  comum::atender();
  comandoSerial();
  const uint32_t agoraMs = millis();
  janelaVento.tick(pulsosVento, agoraMs);
  bemtevi::registroTick(pulsosChuva, cal.mmPorBasculada);
  if (bemtevi::sensoresTick(agoraMs, cal.ajusteTempC)) medir();
  static uint32_t ultimoAviso = 0;
  if (agoraMs - ultimoAviso > 60000u) {
    ultimoAviso = agoraMs;
    avisarNinho();
  }
  delay(2);
}
