#include "RadioLora.h"

#include <Arduino.h>
#include <Preferences.h>
#include <RadioLib.h>
#include <SPI.h>

#include "Ajustes.h"
#include "Lora.h"
#include "Mensagem.h"

namespace comum {

namespace {
SX1262* radio = nullptr;
PinosLora pinos;
bool encontrado = false;
volatile bool chegou = false;
uint32_t recebidas = 0, enviadas = 0;
float ultimoRssi = 0, ultimoSnr = 0;

void IRAM_ATTR aoPacote() { chegou = true; }

const char* const NOMES[] = {"sck", "miso", "mosi", "cs", "dio1", "reset", "busy"};
int8_t* campo(PinosLora& p, uint8_t i) {
  int8_t* c[] = {&p.sck, &p.miso, &p.mosi, &p.cs, &p.dio1, &p.reset, &p.busy};
  return c[i];
}

void lerGravados(const PinosLora& padrao) {
  pinos = padrao;
  Preferences p;
  if (!p.begin("lora", true)) return;
  if (p.isKey("ligado")) {
    pinos.ligado = p.getBool("ligado", padrao.ligado);
    for (uint8_t i = 0; i < 7; i++) *campo(pinos, i) = p.getChar(NOMES[i], *campo(pinos, i));
  }
  p.end();
}

// Sem o módulo LoRa ligado, o RadioLib espera o BUSY por dezenas de segundos a cada comando e a
// placa demora a ligar. O SX1262 parado segura o BUSY em nível baixo; sem módulo, o pino solto
// vai para alto pelo resistor interno. Melhor conferir isso antes.
bool moduloResponde(const PinosLora& p) {
  pinMode(p.busy, INPUT_PULLUP);
  pinMode(p.cs, OUTPUT);
  digitalWrite(p.cs, LOW);  // acorda o rádio que ficou dormindo
  delayMicroseconds(100);
  digitalWrite(p.cs, HIGH);
  if (p.reset >= 0) {
    pinMode(p.reset, OUTPUT);
    digitalWrite(p.reset, LOW);
    delay(2);
    digitalWrite(p.reset, HIGH);
  }
  const uint32_t inicio = millis();
  do {
    delay(1);
    if (digitalRead(p.busy) == LOW) return true;
  } while (millis() - inicio < 100);
  return false;
}

bool entregar(void (*aoReceber)(const uint8_t*, size_t)) {
  uint8_t m[PEDACO_MENSAGEM_MAX];
  const size_t n = radio->getPacketLength();
  bool ok = false;
  if (n >= TAMANHO_MENSAGEM && n <= sizeof(m) && radio->readData(m, n) == RADIOLIB_ERR_NONE) {
    recebidas++;
    ultimoRssi = radio->getRSSI();
    ultimoSnr = radio->getSNR();
    aoReceber(m, n);
    ok = true;
  }
  radio->startReceive();
  return ok;
}
}  // namespace

bool loraIniciar(const PinosLora& padrao) {
  lerGravados(padrao);
  if (!pinos.ligado || pinos.cs < 0 || pinos.sck < 0 || pinos.dio1 < 0 || pinos.busy < 0) {
    Serial.println("[lora] desligado nos ajustes ou sem pinos: segue sem");
    return false;
  }
  if (!moduloResponde(pinos)) {
    Serial.println("[lora] nenhum modulo ligado (BUSY solto): segue sem");
    return false;
  }
  // O SPI principal (FSPI). Pode dividir o barramento com outro aparelho (o display do Sabiá Lite):
  // mesmos SCK e MOSI, CS próprio. Nesse caso, ligue o rádio ANTES do outro (o primeiro begin vale).
  SPI.begin(pinos.sck, pinos.miso, pinos.mosi, -1);
  radio = new SX1262(new Module(pinos.cs, pinos.dio1, pinos.reset, pinos.busy, SPI));
  // Módulos com cristal compensado (TCXO, ex.: E22, Heltec) pedem 1,8 V; os sem TCXO, 0.
  int16_t r = radio->begin(LORA_FREQUENCIA_MHZ, LORA_BANDA_KHZ, LORA_SF, LORA_CR, LORA_PALAVRA, LORA_POTENCIA_DBM, LORA_PREAMBULO, 1.8f);
  if (r != RADIOLIB_ERR_NONE)
    r = radio->begin(LORA_FREQUENCIA_MHZ, LORA_BANDA_KHZ, LORA_SF, LORA_CR, LORA_PALAVRA, LORA_POTENCIA_DBM, LORA_PREAMBULO, 0.0f);
  if (r != RADIOLIB_ERR_NONE) {
    Serial.printf("[lora] nao encontrado (%d): segue sem\n", r);
    return false;
  }
  radio->setDio2AsRfSwitch(true);
  radio->setPacketReceivedAction(aoPacote);
  encontrado = radio->startReceive() == RADIOLIB_ERR_NONE;
  Serial.printf("[lora] %s em %.1f MHz\n", encontrado ? "ouvindo" : "com erro", LORA_FREQUENCIA_MHZ);
  return encontrado;
}

bool loraLigado() { return encontrado; }

void loraAtender(void (*aoReceber)(const uint8_t* m, size_t n)) {
  if (!encontrado || !chegou) return;
  chegou = false;
  entregar(aoReceber);
}

bool loraEnviar(const uint8_t* m, size_t n) {
  if (!encontrado) return false;
  const bool ok = radio->transmit(m, n) == RADIOLIB_ERR_NONE;  // ~0,2 s com SF9
  if (ok) enviadas++;
  chegou = false;
  radio->startReceive();
  return ok;
}

void loraEscutar(uint32_t ms, void (*aoReceber)(const uint8_t* m, size_t n)) {
  if (!encontrado) return;
  const uint32_t inicio = millis();
  while (millis() - inicio < ms) {
    if (chegou) { chegou = false; entregar(aoReceber); }
    delay(5);
  }
}

void loraDormir() {
  if (encontrado) radio->sleep();
}

void loraEstado(JsonObject e) {
  JsonObject l = e["lora"].to<JsonObject>();
  l["ligado"] = encontrado;  // o mesmo nome de antes: a página do Ninho já lê assim
  l["nos_ajustes"] = pinos.ligado;
  if (!encontrado) return;
  l["recebidas"] = recebidas;
  l["enviadas"] = enviadas;
  if (recebidas) {
    l["rssi"] = ultimoRssi;
    l["snr"] = ultimoSnr;
  }
}

void loraLerConfig(JsonObject cfg) {
  cfg["lora_ligado"] = pinos.ligado;
  for (uint8_t i = 0; i < 7; i++) cfg[String("lora_") + NOMES[i]] = *campo(pinos, i);
}

const char* loraAplicarConfig(JsonVariantConst c) {
  if (c["lora_ligado"].isNull()) return nullptr;  // não veio: fica como está
  PinosLora novo = pinos;
  novo.ligado = c["lora_ligado"] | pinos.ligado;
  for (uint8_t i = 0; i < 7; i++) {
    const int v = c[String("lora_") + NOMES[i]] | static_cast<int>(*campo(pinos, i));
    if (v < -1 || v > 48) return "Rádio LoRa: pino fora da faixa (-1 a 48)";
    *campo(novo, i) = static_cast<int8_t>(v);
  }
  if (novo.ligado && (novo.cs < 0 || novo.sck < 0 || novo.dio1 < 0 || novo.busy < 0))
    return "Rádio LoRa: faltam pinos (SCK, CS, DIO1 e BUSY são obrigatórios)";
  Preferences p;
  if (!p.begin("lora", false)) return "Rádio LoRa: não gravou";
  p.putBool("ligado", novo.ligado);
  for (uint8_t i = 0; i < 7; i++) p.putChar(NOMES[i], *campo(novo, i));
  p.end();
  pinos = novo;  // o rádio só muda ao reiniciar
  return nullptr;
}

}  // namespace comum
