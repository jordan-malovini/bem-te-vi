// BEM-TE-VI - estação meteorológica do ecossistema.
//
// A parte da estação vem do Sabiá, onde já funciona na placa:
//   - BME280 ou BMP280 (acha sozinho qual é) e VEML7700 (luz): src/sensores.cpp
//   - anemômetro: média de 2 min e rajada de 3 s nos últimos 10 min (JanelaVento)
//   - pluviômetro: um pulso por basculada, com filtro de repique de 80 ms
// O registro (um arquivo por dia na memória da placa), o histórico dos
// gráficos, a planilha CSV e o envio ao Google Drive também são do Sabiá:
// src/registro.cpp. A estação funciona sozinha, sem o Ninho; a cada minuto
// também manda clima, vento e raio por ESP-NOW (e por LoRa, se houver o módulo)
// para quem estiver ouvindo.
// Raio (AS3935): src/detector_raio.cpp, ainda não testado na placa.
// Próximos passos: biruta, energia solar e dormir entre leituras.
//
// Monitor serial (115200): "i2c" lista quem responde no barramento;
// "raio 12" finge um raio a 12 km, para testar a página e o registro na bancada.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>

#include "Base.h"
#include "Medidas.h"
#include "Ajustes.h"
#include "AjustesRadio.h"
#include "Mensagem.h"
#include "Raio.h"
#include "Resumo.h"
#include "RadioLora.h"
#include "RadioPerto.h"
#include "pinos.h"
#include "detector_raio.h"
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
static bemtevi::AjustesRaio ajRaio;
static void lerCalibracao() {
  Preferences p;
  p.begin("estacao", true);
  cal.mmPorBasculada = p.getFloat("mm", cal.mmPorBasculada);
  cal.ventoMsPorHz = p.getFloat("vento", cal.ventoMsPorHz);
  cal.ajusteTempC = p.getFloat("temp", cal.ajusteTempC);
  ajRaio.exterior = p.getBool("raioExt", ajRaio.exterior);
  ajRaio.ruido = p.getUChar("raioRuido", ajRaio.ruido) & 0x07;
  ajRaio.sintonia = p.getUChar("raioSint", ajRaio.sintonia) & 0x0F;
  ajRaio.mascarar = p.getBool("raioMasc", ajRaio.mascarar);
  p.end();
  if (bemtevi::validarCalibracao(cal)) cal = bemtevi::Calibracao{};
}
static void lerAjustes(JsonObject c) {
  c["mm_por_basculada"] = cal.mmPorBasculada;
  c["vento_ms_por_hz"] = cal.ventoMsPorHz;
  c["ajuste_temp_c"] = cal.ajusteTempC;
  c["raio_exterior"] = ajRaio.exterior;
  c["raio_ruido"] = ajRaio.ruido;
  c["raio_sintonia"] = ajRaio.sintonia;
  c["raio_mascarar"] = ajRaio.mascarar;
  comum::loraLerConfig(c);  // pinos do rádio LoRa (Ajustes > Rádio LoRa)
}
static const char* gravarAjustes(JsonVariantConst c) {
  if (const char* e = comum::loraAplicarConfig(c)) return e;
  bemtevi::Calibracao nova = cal;
  if (c["mm_por_basculada"].is<float>()) nova.mmPorBasculada = c["mm_por_basculada"];
  if (c["vento_ms_por_hz"].is<float>()) nova.ventoMsPorHz = c["vento_ms_por_hz"];
  if (c["ajuste_temp_c"].is<float>()) nova.ajusteTempC = c["ajuste_temp_c"];
  if (const char* e = bemtevi::validarCalibracao(nova)) return e;
  bemtevi::AjustesRaio r = ajRaio;
  if (c["raio_exterior"].is<bool>()) r.exterior = c["raio_exterior"];
  if (c["raio_mascarar"].is<bool>()) r.mascarar = c["raio_mascarar"];
  if (c["raio_ruido"].is<int>()) {
    const int v = c["raio_ruido"];
    if (v < 0 || v > 7) return "nivel de ruido do raio vai de 0 a 7";
    r.ruido = static_cast<uint8_t>(v);
  }
  if (c["raio_sintonia"].is<int>()) {
    const int v = c["raio_sintonia"];
    if (v < 0 || v > 15) return "sintonia do raio vai de 0 a 15";
    r.sintonia = static_cast<uint8_t>(v);
  }
  Preferences p;
  p.begin("estacao", false);
  p.putFloat("mm", nova.mmPorBasculada);
  p.putFloat("vento", nova.ventoMsPorHz);
  p.putFloat("temp", nova.ajusteTempC);
  p.putBool("raioExt", r.exterior);
  p.putUChar("raioRuido", r.ruido);
  p.putUChar("raioSint", r.sintonia);
  p.putBool("raioMasc", r.mascarar);
  p.end();
  cal = nova;
  ajRaio = r;
  bemtevi::raioAplicar(ajRaio);
  return nullptr;
}

// Raio (AS3935): os últimos na memória para o cartão, cada um no registro do dia.
static bemtevi::RaiosRecentes raios;
static uint16_t interferenciasHoje = 0, ruidoAltoHoje = 0, raiosParaNinho = 0;
static bool raioPerto = false;  // raio a 10 km ou menos: avisa o Ninho já, sem esperar os 5 min
static uint32_t diaDosContadores = 0;
static void tratarRaio(const bemtevi::EventoRaio& ev) {
  const uint32_t dia = (static_cast<int32_t>(comum::agora()) + comum::config().fuso_min * 60) / 86400;  // hora local
  if (dia != diaDosContadores) {
    diaDosContadores = dia;
    interferenciasHoje = ruidoAltoHoje = 0;
  }
  switch (ev.tipo) {
    case bemtevi::TipoRaio::Raio:
      if (ev.km == 0) break;  // mais de 40 km: o chip não diz onde
      raios.registrar(comum::agora(), ev.km);
      bemtevi::registroRaio(ev.km, ev.energia);
      if (raiosParaNinho < 255) raiosParaNinho++;
      if (ev.km <= 10) raioPerto = true;
      Serial.printf("Raio a %u km (energia %lu)\r\n", ev.km, static_cast<unsigned long>(ev.energia));
      break;
    case bemtevi::TipoRaio::Interferencia:
      if (interferenciasHoje < UINT16_MAX) interferenciasHoje++;
      break;
    case bemtevi::TipoRaio::RuidoAlto:
      if (ruidoAltoHoje < UINT16_MAX) ruidoAltoHoje++;
      break;
    default:
      break;
  }
}

static bemtevi::JanelaVento janelaVento;
static float temperatura = NAN, umidade = NAN, pressao = NAN, luz = NAN;
static float vento = NAN, rajada = NAN, chuvaHoje = 0;
static bemtevi::ChuvaDoDia chuvaDoDia;
static uint32_t medidoEm = 0;
static constexpr uint16_t MEU_ID_RADIO = 1;  // o número desta estação nas mensagens de rádio
static bemtevi::Resumo resumo;  // o que vai ao Ninho a cada 5 min (lib/Medidas/src/Resumo.h)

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
  resumo.somar(temperatura, umidade, pressao, luz, vento, rajada);
  medidoEm = comum::agora();
}

static void preencherEstado(JsonObject e) {
  e["radio_id"] = MEU_ID_RADIO;  // o Ninho sabe que o que ouve por este número é esta estação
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
  if (bemtevi::raioPresente()) {
    const uint32_t agora = comum::agora();
    c["raio_km"] = raios.maisPertoKm(agora);  // 0 = nenhum na última meia hora; 1 = em cima
    c["raios_hoje"] = bemtevi::registroRaiosHoje();
    c["raios_hora"] = raios.naUltimaHora(agora);
    if (const char* t = bemtevi::textoTendencia(raios.tendencia(agora))) c["raio_tendencia"] = t;
    if (raios.ultimoTempo()) c["raio_ultimo"] = raios.ultimoTempo();
  }
  JsonObject r = e["raio"].to<JsonObject>();
  r["sensor"] = bemtevi::raioPresente();
  if (bemtevi::raioPresente()) r["endereco"] = bemtevi::raioEndereco();
  r["interferencias_hoje"] = interferenciasHoje;
  r["ruido_alto_hoje"] = ruidoAltoHoje;
  bemtevi::registroEstado(e);
}

// Para o Ninho (ESP-NOW, para todos que estiverem ouvindo)
static bool radioPronto = false;
static uint16_t numeroMensagem = 0;

// Ajustes pelo rádio (base comum, AjustesRadio.h): o Ninho pede os ajustes daqui e manda os
// novos em pedaços. O ESP-NOW chama aoReceber na tarefa do Wi-Fi: só copia; o loop trata.
static uint8_t filaRadio[4][comum::PEDACO_MENSAGEM_MAX];
static uint8_t filaTamanho[4];
static volatile uint8_t filaEntra = 0, filaSai = 0;
static void aoReceber(const esp_now_recv_info_t*, const uint8_t* dados, int n) {
  if (n < static_cast<int>(comum::TAMANHO_MENSAGEM) || n > static_cast<int>(comum::PEDACO_MENSAGEM_MAX)) return;
  const uint8_t proximo = (filaEntra + 1) % 4;
  if (proximo == filaSai) return;
  memcpy(filaRadio[filaEntra], dados, n);
  filaTamanho[filaEntra] = static_cast<uint8_t>(n);
  filaEntra = proximo;
}
static void mandarRadio(const uint8_t* m, size_t n);

static void iniciarRadio() {
  if (esp_now_init() != ESP_OK) return;
  esp_now_register_recv_cb(aoReceber);
  comum::ajustesRadioIniciar(MEU_ID_RADIO, mandarRadio);
  radioPronto = true;  // para mandar: comum::pertoEnviar (RadioPerto.h)
}

// LoRa (opcional, base comum): mesmos pinos padrão de include/pinos.h, que dá para trocar em Ajustes
static void iniciarLora() {
  comum::PinosLora p;
  p.sck = PINO_LORA_SCK;
  p.miso = PINO_LORA_MISO;
  p.mosi = PINO_LORA_MOSI;
  p.cs = PINO_LORA_CS;
  p.dio1 = PINO_LORA_DIO1;
  p.reset = PINO_LORA_RESET;
  p.busy = PINO_LORA_BUSY;
  comum::loraIniciar(p);
}

// Tudo o que vai ao Ninho sai pelos dois caminhos: ESP-NOW (perto) e LoRa (longe, se houver)
static void mandarRadio(const uint8_t* m, size_t n) {
  if (radioPronto) comum::pertoEnviar(m, n);
  comum::loraEnviar(m, n);
}

// O que chega pelo LoRa entra na mesma fila do ESP-NOW
static void aoReceberLora(const uint8_t* dados, size_t n) {
  const uint8_t proximo = (filaEntra + 1) % 4;
  if (n > comum::PEDACO_MENSAGEM_MAX || proximo == filaSai) return;
  memcpy(filaRadio[filaEntra], dados, n);
  filaTamanho[filaEntra] = static_cast<uint8_t>(n);
  filaEntra = proximo;
}

// O resumo dos últimos 5 min: médias, a maior rajada, a chuva do dia e os raios desde o último aviso.
static void avisarNinho() {
  bemtevi::Resumo::Valores x = resumo.fechar();
  if (!radioPronto && !comum::loraLigado()) return;
  if (!x.leituras) {  // sem leitura no período (sensor sumiu): vai o último valor
    x.temperatura = temperatura; x.umidade = umidade; x.pressao = pressao; x.vento = vento; x.rajada = rajada;
  }
  uint8_t m[comum::TAMANHO_MENSAGEM];
  comum::DadosClima c{};
  // Sem a medida, vai "sem valor" (e não zero): o Ninho não mostra nem grava
  c.temperatura_x10 = isnan(x.temperatura) ? comum::SEM_TEMPERATURA : static_cast<int16_t>(lroundf(x.temperatura * 10));
  c.umidade_x10 = isnan(x.umidade) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(x.umidade * 10));
  c.pressao_x10 = isnan(x.pressao) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(x.pressao * 10));
  c.chuva_x10 = static_cast<uint16_t>(lroundf(chuvaHoje * 10));
  comum::montarClima(m, comum::Cabecalho{comum::TipoMensagem::Clima, MEU_ID_RADIO, ++numeroMensagem, 0}, c);
  mandarRadio(m, sizeof(m));
  comum::DadosVento v{isnan(x.vento) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(x.vento * 10)),
                      isnan(x.rajada) ? comum::SEM_VALOR : static_cast<uint16_t>(lroundf(x.rajada * 10)),
                      comum::SEM_VALOR, bemtevi::raioPresente() ? raios.maisPertoKm(comum::agora()) : comum::SEM_DETECTOR_RAIO,
                      static_cast<uint8_t>(raiosParaNinho)};
  raiosParaNinho = 0;
  comum::montarVento(m, comum::Cabecalho{comum::TipoMensagem::Vento, MEU_ID_RADIO, numeroMensagem, 0}, v);
  mandarRadio(m, sizeof(m));
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[bem-te-vi] iniciando");
  Wire.begin(PINO_SDA, PINO_SCL);
  bemtevi::sensoresIniciar();
  bemtevi::registroIniciar();
  lerCalibracao();
  bemtevi::raioIniciar(ajRaio);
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
  iniciarLora();
  medir();
}

static void comandoSerial() {
  static String linha;
  while (Serial.available()) {
    const char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (linha.length() < 40) linha += ch; continue; }
    linha.trim();
    if (linha == "i2c") {
      bemtevi::sensoresVarrerI2c();
    } else if (linha.startsWith("raio")) {  // "raio 12": finge um raio a 12 km (teste de bancada)
      const int km = linha.length() > 5 ? linha.substring(5).toInt() : 10;
      bemtevi::EventoRaio ev;
      ev.tipo = bemtevi::TipoRaio::Raio;
      ev.km = km >= 1 && km <= 40 ? static_cast<uint8_t>(km) : 10;
      tratarRaio(ev);
      Serial.printf("AS3935 %s\r\n", bemtevi::raioPresente() ? "encontrado" : "nao encontrado (raio fingido gravado assim mesmo)");
    } else if (linha.length()) {
      Serial.println("comandos: i2c, raio <km>");
    }
    linha = "";
  }
}

void loop() {
  comum::atender();
  comum::loraAtender(aoReceberLora);
  while (filaSai != filaEntra) {
    comum::ajustesRadioReceber(filaRadio[filaSai], filaTamanho[filaSai]);
    filaSai = (filaSai + 1) % 4;
  }
  comum::ajustesRadioTick();
  comandoSerial();
  const uint32_t agoraMs = millis();
  janelaVento.tick(pulsosVento, agoraMs);
  bemtevi::registroTick(pulsosChuva, cal.mmPorBasculada);
  if (bemtevi::sensoresTick(agoraMs, cal.ajusteTempC)) medir();
  tratarRaio(bemtevi::raioTick(agoraMs));
  // O primeiro aviso sai 1 min depois de ligar (o Ninho já fica sabendo da estação); depois, de 5 em 5 min
  static uint32_t ultimoAviso = 0;
  if (ultimoAviso == 0 ? agoraMs > 60000u : (agoraMs - ultimoAviso >= 5UL * 60UL * 1000UL || (raioPerto && agoraMs - ultimoAviso > 30000u))) {
    raioPerto = false;
    ultimoAviso = agoraMs;
    avisarNinho();
  }
  delay(2);
}
