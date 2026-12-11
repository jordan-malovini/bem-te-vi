// BEM-TE-VI - estação meteorológica do ecossistema.
//
// Hoje: base comum (rede, página, ajustes), BME280 (temperatura, umidade e
// pressão), pluviômetro e anemômetro por pulsos, gráfico de temperatura das
// últimas 48 h na memória, e a cada minuto manda clima e vento por ESP-NOW
// para o Ninho. Próximos passos: luz (VEML7700), raio (AS3935), biruta, LoRa,
// energia solar e dormir entre leituras.
#include <Adafruit_BME280.h>
#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>

#include "Base.h"
#include "Medidas.h"
#include "Mensagem.h"
#include "pinos.h"

static constexpr uint32_t REPIQUE_US = 5000;  // pulsos mais próximos que isso são repique do reed
static volatile uint32_t pulsosChuva = 0, pulsosVento = 0;
static volatile uint32_t ultimoChuvaUs = 0, ultimoVentoUs = 0;

static void IRAM_ATTR isrChuva() {
  const uint32_t t = micros();
  if (t - ultimoChuvaUs > REPIQUE_US) pulsosChuva++;
  ultimoChuvaUs = t;
}
static void IRAM_ATTR isrVento() {
  const uint32_t t = micros();
  if (t - ultimoVentoUs > REPIQUE_US) pulsosVento++;
  ultimoVentoUs = t;
}

static Adafruit_BME280 bme;
static bool temBme = false;
static float temperatura = NAN, umidade = NAN, pressao = NAN;
static float vento = 0, rajada = 0, chuvaHoje = 0;
static bemtevi::ChuvaDoDia chuvaDoDia;
static bemtevi::Serie<96> serieTemperatura;  // 48 h a cada 30 min
static uint32_t medidoEm = 0;

static void medir() {
  if (temBme) {
    temperatura = bme.readTemperature();
    umidade = bme.readHumidity();
    pressao = bme.readPressure() / 100.0f;
  }
  const int32_t local = static_cast<int32_t>(comum::agora()) + comum::config().fuso_min * 60;
  chuvaHoje = chuvaDoDia.atualizar(pulsosChuva, static_cast<uint32_t>(local / 86400));
  medidoEm = comum::agora();
}

// Vento: média de 1 min e maior rajada (janela de 3 s) dentro desse minuto.
static void cuidarDoVento() {
  static uint32_t inicioMinuto = millis(), inicioJanela = millis(), pulsosMinuto = 0, pulsosJanela = 0;
  static float maior = 0;
  const uint32_t agora = millis();
  if (agora - inicioJanela >= 3000) {
    const uint32_t p = pulsosVento;
    maior = max(maior, bemtevi::ventoMs(p - pulsosJanela, agora - inicioJanela));
    pulsosJanela = p;
    inicioJanela = agora;
  }
  if (agora - inicioMinuto >= 60000) {
    const uint32_t p = pulsosVento;
    vento = bemtevi::ventoMs(p - pulsosMinuto, agora - inicioMinuto);
    rajada = maior;
    maior = 0;
    pulsosMinuto = p;
    inicioMinuto = agora;
  }
}

static void preencherEstado(JsonObject e) {
  JsonObject c = e["clima"].to<JsonObject>();
  if (!isnan(temperatura)) c["temperatura"] = temperatura;
  if (!isnan(umidade)) c["umidade"] = umidade;
  if (!isnan(pressao)) c["pressao"] = pressao;
  c["chuva_hoje_mm"] = chuvaHoje;
  c["vento_ms"] = vento;
  c["rajada_ms"] = rajada;
  c["tempo"] = medidoEm;
}

static void historico(const char* serie, uint32_t desde, uint32_t ate, JsonArray pontos) {
  if (strcmp(serie, "temperatura") != 0) return;
  for (size_t i = 0; i < serieTemperatura.quantos(); i++) {
    uint32_t t;
    int16_t v;
    serieTemperatura.ponto(i, t, v);
    if (t < desde || t > ate) continue;
    JsonArray p = pontos.add<JsonArray>();
    p.add(t);
    p.add(v);
  }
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
  comum::DadosVento v{static_cast<uint16_t>(lroundf(vento * 10)), static_cast<uint16_t>(lroundf(rajada * 10)),
                      comum::SEM_VALOR, 0, 0};
  comum::montarVento(m, comum::Cabecalho{comum::TipoMensagem::Vento, 1, numeroMensagem, 0}, v);
  esp_now_send(TODOS, m, sizeof(m));
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[bem-te-vi] iniciando");
  Wire.begin(PINO_SDA, PINO_SCL);
  temBme = bme.begin(0x76, &Wire) || bme.begin(0x77, &Wire);
  Serial.printf("[bem-te-vi] BME280 %s\n", temBme ? "ok" : "nao encontrado");
  pinMode(PINO_PLUVIOMETRO, INPUT_PULLUP);
  pinMode(PINO_ANEMOMETRO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PINO_PLUVIOMETRO), isrChuva, FALLING);
  attachInterrupt(digitalPinToInterrupt(PINO_ANEMOMETRO), isrVento, FALLING);
  comum::Ganchos g;
  g.versao = "0.1";
  g.estado = preencherEstado;
  g.historico = historico;
  comum::iniciar(g);
  iniciarRadio();
  medir();
}

void loop() {
  comum::atender();
  cuidarDoVento();
  static uint32_t ultimaMedida = 0, ultimoPonto = 0;
  if (millis() - ultimaMedida > 60000u) {
    ultimaMedida = millis();
    medir();
    avisarNinho();
  }
  if (comum::horaValida() && !isnan(temperatura) && (ultimoPonto == 0 || comum::agora() - ultimoPonto >= 1800)) {
    ultimoPonto = comum::agora();
    serieTemperatura.guardar(ultimoPonto, static_cast<int16_t>(lroundf(temperatura * 10)));
  }
  delay(2);
}
