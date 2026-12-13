#include "AjustesRadio.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "Ajustes.h"
#include "Base.h"

namespace comum {

static uint16_t meuId = 0, numero = 0;
static MandarRadio mandar = nullptr;
static Montador montador;
static Enviador enviador;
static uint32_t ultimoEnvioMs = 0, ultimaRecepcaoMs = 0;
static uint8_t transferenciaEnvio = 0;

void ajustesRadioIniciar(uint16_t id, MandarRadio m) {
  meuId = id;
  mandar = m;
}

static void mandarPedaco() {
  uint8_t m[PEDACO_MENSAGEM_MAX];
  const size_t n = enviador.proximaMensagem(m, meuId, ++numero);
  if (!n || !mandar) return;
  mandar(m, n);
  ultimoEnvioMs = millis();
}

bool ajustesRadioReceber(const uint8_t* m, size_t n) {
  if (!mandar) return false;
  Pedaco p;
  if (lerPedaco(m, n, p)) {
    if (p.id != meuId) return true;
    ultimaRecepcaoMs = millis();
    const uint8_t proximo = montador.receber(p);
    Resultado r = Resultado::Seguindo;
    if (montador.crcErrado()) r = Resultado::CrcErrado;
    if (montador.completo()) {
      JsonDocument doc;
      const char* erro = deserializeJson(doc, montador.documento()) ? "ajustes ilegiveis"
                                                                    : aplicarConfig(doc.as<JsonVariantConst>());
      r = erro ? Resultado::Recusado : Resultado::Aplicado;
      Serial.printf("[ajustes] pelo radio: %s\n", erro ? erro : "aplicados");
    }
    uint8_t ok[TAMANHO_MENSAGEM];
    montarAjustesOk(ok, meuId, ++numero, p.transferencia, proximo, r, 0);
    mandar(ok, sizeof(ok));
    if (montador.completo()) montador.limpar();  // repetido do último pedaço: o Ninho já sabe (confirmação acima)
    return true;
  }
  AjustesOk a;
  if (lerAjustesOk(m, n, a)) {
    if (a.id != meuId || a.direcao != 1) return true;
    enviador.confirmado(a);
    if (enviador.ativo()) mandarPedaco();
    return true;
  }
  Cabecalho c;
  if (lerCabecalho(m, n, c) && c.tipo == TipoMensagem::Ordem) {
    const DadosOrdem o = lerOrdem(m);
    if (o.pedido != Pedido::EnviarAjustes || !ordemValeParaMim(c, o, meuId)) return false;
    JsonDocument doc;
    lerConfig(doc);
    std::string texto;
    serializeJson(doc, texto);
    enviador.comecar(texto, ++transferenciaEnvio);
    mandarPedaco();
    return true;
  }
  return false;
}

void ajustesRadioTick() {
  if (enviador.ativo() && millis() - ultimoEnvioMs > 1500) mandarPedaco();
}

bool ajustesRadioOcupado() { return enviador.ativo() || (ultimaRecepcaoMs && millis() - ultimaRecepcaoMs < 5000); }

}  // namespace comum
