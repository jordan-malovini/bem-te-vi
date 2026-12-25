// COMUM - base de rede e página (ver Base.h). Veio do rede.cpp do João-de-Barro,
// sem a parte de dormir e acordar (cada módulo cuida da própria energia).
#include "Base.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_flash.h>
#include <esp_partition.h>
#include <esp_random.h>
#include <sys/time.h>
#include <time.h>

#include "MarcaFirmware.h"
#include "Texto.h"
#include "modulo_gerado.h"
#include "pagina_gz.h"

namespace comum {

static constexpr uint32_t HORA_MINIMA = 1704067200;  // 01/01/2024
static const char* const TIPO_JSON = "application/json";

static WebServer web(80);
static DNSServer dns;
static Ganchos ganchos;
static ConfigBase cfg;
static char token[17] = "";
static char ssidAp[40] = "";
static bool apLigado = false, conectada = false, reconfigurar = false, reiniciar = false, horaFeita = false;
static bool pedidoNuvem = false;
static uint32_t ultimaTentativaMs = 0, conectadaDesdeMs = 0, semCasaDesdeMs = 0;
static uint32_t ultimoEnvio = 0, falhaNuvemMs = 0;
static bool nuvemFalhou = false;
static String ultimoErroNuvem;
// Depois de um envio que falhou, o próximo automático espera isto (cada tentativa segura a página).
static constexpr uint32_t ESPERA_APOS_FALHA_MS = 5 * 60000u;

// ---------------------------------------------------------------- ajustes na NVS
static void carregar() {
  copiarTexto(cfg.nome, sizeof(cfg.nome), MODULO_NOME);
  copiarTexto(cfg.senha_ajustes, sizeof(cfg.senha_ajustes), MODULO_SENHA_PADRAO);
  copiarTexto(cfg.senha_wifi, sizeof(cfg.senha_wifi), MODULO_SENHA_WIFI_PADRAO);
  Preferences p;
  if (!p.begin(MODULO_CHAVE, true)) return;  // primeira vez: fica o padrão
  auto texto = [&](const char* chave, char* destino, size_t tamanho) {
    if (p.isKey(chave)) p.getString(chave, destino, tamanho);
  };
  texto("nome", cfg.nome, sizeof(cfg.nome));
  texto("senha", cfg.senha_ajustes, sizeof(cfg.senha_ajustes));
  texto("senhaAp", cfg.senha_wifi, sizeof(cfg.senha_wifi));
  texto("casaNome", cfg.casa_nome, sizeof(cfg.casa_nome));
  texto("casaSenha", cfg.casa_senha, sizeof(cfg.casa_senha));
  texto("nuvemUrl", cfg.nuvem_url, sizeof(cfg.nuvem_url));
  texto("sessao", token, sizeof(token));
  cfg.ap_sempre = p.getBool("apSempre", cfg.ap_sempre);
  cfg.ntp = p.getBool("ntp", cfg.ntp);
  cfg.fuso_min = p.getShort("fuso", cfg.fuso_min);
  cfg.nuvem = p.getBool("nuvem", cfg.nuvem);
  cfg.nuvem_min = p.getUShort("nuvemMin", cfg.nuvem_min);
  p.end();
}

static bool salvar() {
  Preferences p;
  if (!p.begin(MODULO_CHAVE, false)) return false;
  p.putString("nome", cfg.nome);
  p.putString("senha", cfg.senha_ajustes);
  p.putString("senhaAp", cfg.senha_wifi);
  p.putString("casaNome", cfg.casa_nome);
  p.putString("casaSenha", cfg.casa_senha);
  p.putString("nuvemUrl", cfg.nuvem_url);
  p.putBool("apSempre", cfg.ap_sempre);
  p.putBool("ntp", cfg.ntp);
  p.putShort("fuso", cfg.fuso_min);
  p.putBool("nuvem", cfg.nuvem);
  p.putUShort("nuvemMin", cfg.nuvem_min);
  p.end();
  return true;
}

// Gera um token novo e grava. Os celulares com o token antigo pedem a senha.
static void novaSessao() {
  snprintf(token, sizeof(token), "%08lx%08lx", static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()));
  Preferences p;
  if (p.begin(MODULO_CHAVE, false)) {
    p.putString("sessao", token);
    p.end();
  }
}

// ---------------------------------------------------------------- hora
uint32_t agora() { return static_cast<uint32_t>(time(nullptr)); }
bool horaValida() { return agora() >= HORA_MINIMA; }

static void acertarRelogio(uint32_t s) {
  timeval tv{static_cast<time_t>(s), 0};
  settimeofday(&tv, nullptr);
}

// ---------------------------------------------------------------- respostas
WebServer& servidor() { return web; }
const ConfigBase& config() { return cfg; }
bool casaConectada() { return conectada; }

void responderJson(int codigo, const JsonDocument& doc) {
  String saida;
  serializeJson(doc, saida);
  web.send(codigo, TIPO_JSON, saida);
}

void responderOk() {
  JsonDocument doc;
  doc["ok"] = true;
  responderJson(200, doc);
}

void erro(int codigo, const char* mensagem) {
  JsonDocument doc;
  doc["erro"] = mensagem;
  responderJson(codigo, doc);
}

String identificacaoNuvem(const char* tipo) {
  String s = String("&modulo=") + tipo + "&nome=";
  for (const char* c = cfg.nome; *c; c++) {
    const unsigned char b = static_cast<unsigned char>(*c);
    if (isalnum(b) || b == '-' || b == '_' || b == '.') s += static_cast<char>(b);
    else { char h[4]; snprintf(h, sizeof(h), "%%%02X", b); s += h; }
  }
  return s;
}

bool lerCorpo(JsonDocument& doc) {
  if (deserializeJson(doc, web.arg("plain"))) {
    erro(400, "JSON invalido");
    return false;
  }
  return true;
}

// A senha também vale por cookie "<chave>_token" (a página guarda os dois): a tela de um
// módulo mostrada dentro do Ninho não consegue mandar o cabeçalho X-Token.
static String tokenDoCookie() {
  const String c = web.header("Cookie"), nome = String(MODULO_CHAVE) + "_token=";
  int i = c.indexOf(nome);
  while (i > 0 && c[i - 1] != ' ' && c[i - 1] != ';') i = c.indexOf(nome, i + 1);  // não pega "outro_ninho_token"
  if (i < 0) return String();
  const int fim = c.indexOf(';', i);
  return c.substring(i + nome.length(), fim < 0 ? c.length() : fim);
}

bool autorizadoSemResponder() {
  if (tokenIgual(token, web.header("X-Token").c_str())) return true;
  const String doCookie = tokenDoCookie();
  return doCookie.length() && tokenIgual(token, doCookie.c_str());
}

bool autorizado() {
  if (tokenIgual(token, web.header("X-Token").c_str())) return true;
  const String doCookie = tokenDoCookie();
  if (doCookie.length() && tokenIgual(token, doCookie.c_str())) return true;
  erro(401, "entre com a senha");
  return false;
}

// ---------------------------------------------------------------- rede
static void conectarCasa() {
  conectada = false;
  ultimaTentativaMs = semCasaDesdeMs = millis();
  if (!cfg.casa_nome[0]) return;
  WiFi.begin(cfg.casa_nome, cfg.casa_senha);
  Serial.printf("[rede] entrando no Wi-Fi \"%s\"\n", cfg.casa_nome);
}

static void ligarAp() {
  if (apLigado) return;
  WiFi.mode(cfg.casa_nome[0] ? WIFI_AP_STA : WIFI_AP);
  apLigado = WiFi.softAP(ssidAp, cfg.senha_wifi);
  if (apLigado) dns.start(53, "*", WiFi.softAPIP());
}

static void desligarAp() {
  if (!apLigado) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apLigado = false;
}

// ---------------------------------------------------------------- endereços
static void tratarPagina() {
  web.sendHeader("Content-Encoding", "gzip");
  web.sendHeader("Cache-Control", "no-cache");
  web.send_P(200, "text/html; charset=utf-8", reinterpret_cast<const char*>(PAGINA_GZ), PAGINA_GZ_TAMANHO);
}

// Portal cativo: Android, iPhone e Windows testam endereços próprios ao conectar.
static void redirecionar() {
  const bool pelaCasa = conectada && web.client().localIP() == WiFi.localIP();
  web.sendHeader("Location", pelaCasa ? "/" : "http://192.168.4.1/", true);
  web.send(302, "text/plain", "");
}

static void tratarEstado() {
  JsonDocument doc;
  doc["versao"] = ganchos.versao;
  doc["agora"] = agora();
  doc["hora_valida"] = horaValida();
  doc["nome"] = cfg.nome;
  doc["ap_nome"] = ssidAp;
  JsonObject casa = doc["casa"].to<JsonObject>();
  casa["nome"] = cfg.casa_nome;
  casa["conectada"] = conectada;
  if (conectada) {
    casa["ip"] = WiFi.localIP().toString();
    casa["endereco"] = String("http://") + MODULO_MDNS + ".local";
  }
  if (ganchos.enviarNuvem) {
    JsonObject n = doc["nuvem"].to<JsonObject>();
    n["ligada"] = cfg.nuvem;
    n["ultimo"] = ultimoEnvio;
    if (ultimoErroNuvem.length()) n["erro"] = ultimoErroNuvem;
  }
  if (ganchos.estado) ganchos.estado(doc.as<JsonObject>());
  responderJson(200, doc);
}

static void tratarHora() {
  JsonDocument doc;
  if (!lerCorpo(doc)) return;
  const uint32_t novo = doc["agora"] | 0UL;
  if (novo < HORA_MINIMA) return erro(400, "hora invalida");
  // Sem senha só acerta quem está sem hora ou tem um desvio pequeno (o Ninho faz isso
  // sozinho); o fuso, só quem está sem hora.
  const bool semHora = !horaValida(), dono = autorizadoSemResponder();
  const int64_t desvio = static_cast<int64_t>(novo) - static_cast<int64_t>(agora());
  if (!dono && !semHora && (desvio > 900 || desvio < -900)) return erro(403, "entre com a senha para mudar a hora");
  if ((dono || semHora) && doc["fuso_min"].is<int>()) {
    const int fuso = doc["fuso_min"];
    if (fuso >= -720 && fuso <= 840 && fuso != cfg.fuso_min) {
      cfg.fuso_min = fuso;
      salvar();
    }
  }
  acertarRelogio(novo);
  responderOk();
}

static void tratarEntrar() {
  JsonDocument doc;
  if (!lerCorpo(doc)) return;
  if (strcmp(doc["senha"] | "", cfg.senha_ajustes) != 0) {
    delay(800);  // atrapalha quem tenta adivinhar
    return erro(403, "senha errada");
  }
  if (!token[0]) novaSessao();
  JsonDocument resp;
  resp["token"] = token;
  responderJson(200, resp);
}

// Os ajustes deste módulo como o GET /api/config devolve (sem as senhas). Também é o
// documento que vai pelo rádio para o Ninho ter a cópia (Ajustes.h).
void lerConfig(JsonDocument& doc) {
  doc["nome"] = cfg.nome;
  doc["casa_nome"] = cfg.casa_nome;
  doc["ap_sempre"] = cfg.ap_sempre;
  doc["ntp"] = cfg.ntp;
  doc["fuso_min"] = cfg.fuso_min;
  doc["nuvem"] = cfg.nuvem;
  doc["nuvem_url"] = cfg.nuvem_url;
  doc["nuvem_min"] = cfg.nuvem_min;
  if (ganchos.lerAjustes) ganchos.lerAjustes(doc.as<JsonObject>());
}

static void tratarConfigGet() {
  if (!autorizado()) return;
  JsonDocument doc;
  lerConfig(doc);
  responderJson(200, doc);  // as senhas nunca saem da placa
}

static void copiar(char* destino, size_t tamanho, JsonVariantConst v) {
  if (v.is<const char*>()) copiarTexto(destino, tamanho, v.as<const char*>());
}

// Aplica ajustes (os mesmos campos do POST /api/config): da página ou do rádio.
// nullptr = gravou; senão, o motivo da recusa. *senhaNova = a senha dos ajustes mudou.
const char* aplicarConfig(JsonVariantConst doc, bool* senhaNovaSaida) {
  ConfigBase nova = cfg;
  copiar(nova.nome, sizeof(nova.nome), doc["nome"]);
  if (doc["casa_nome"].is<const char*>()) {
    const bool mesmoNome = strcmp(doc["casa_nome"], nova.casa_nome) == 0;
    copiar(nova.casa_nome, sizeof(nova.casa_nome), doc["casa_nome"]);
    const char* senhaCasa = doc["casa_senha"] | "";
    if (senhaCasa[0] || !mesmoNome) copiarTexto(nova.casa_senha, sizeof(nova.casa_senha), senhaCasa);
    if (!nova.casa_nome[0]) nova.casa_senha[0] = 0;
  }
  nova.ap_sempre = doc["ap_sempre"] | nova.ap_sempre;
  nova.ntp = doc["ntp"] | nova.ntp;
  if (doc["fuso_min"].is<int>()) nova.fuso_min = doc["fuso_min"];
  nova.nuvem = doc["nuvem"] | nova.nuvem;
  copiar(nova.nuvem_url, sizeof(nova.nuvem_url), doc["nuvem_url"]);
  nova.nuvem_min = doc["nuvem_min"] | nova.nuvem_min;
  // Senha em branco mantém a atual
  const char* senha = doc["senha_ajustes"] | "";
  const bool senhaNova = strlen(senha) >= 4 && strcmp(senha, cfg.senha_ajustes) != 0;
  if (senhaNova) copiarTexto(nova.senha_ajustes, sizeof(nova.senha_ajustes), senha);
  const char* senhaAp = doc["senha_wifi"] | "";
  if (strlen(senhaAp) >= 8) copiarTexto(nova.senha_wifi, sizeof(nova.senha_wifi), senhaAp);

  if (const char* e = validarConfigBase(nova)) return e;
  if (ganchos.gravarAjustes) {
    if (const char* e = ganchos.gravarAjustes(doc)) return e;
  }
  const bool mudouRede = strcmp(nova.casa_nome, cfg.casa_nome) != 0 ||
                         strcmp(nova.casa_senha, cfg.casa_senha) != 0 ||
                         nova.ap_sempre != cfg.ap_sempre || strcmp(nova.nome, cfg.nome) != 0;
  cfg = nova;
  if (!salvar()) return "nao gravou";
  if (mudouRede) reconfigurar = true;  // troca depois de responder
  if (senhaNovaSaida) *senhaNovaSaida = senhaNova;
  return nullptr;
}

static void tratarConfigPost() {
  if (!autorizado()) return;
  JsonDocument doc;
  if (!lerCorpo(doc)) return;
  bool senhaNova = false;
  if (const char* e = aplicarConfig(doc.as<JsonVariantConst>(), &senhaNova)) return erro(strcmp(e, "nao gravou") ? 400 : 500, e);
  JsonDocument resp;
  resp["ok"] = true;
  if (senhaNova) {
    novaSessao();  // os outros celulares precisam da senha nova
    resp["token"] = token;
  }
  responderJson(200, resp);
}

static void tratarHistorico() {
  JsonDocument doc;
  JsonArray pontos = doc["pontos"].to<JsonArray>();
  if (ganchos.historico)
    ganchos.historico(web.arg("serie").c_str(), web.arg("desde").toInt(), web.arg("ate").toInt(), pontos);
  responderJson(200, doc);
}

static void tratarNuvem() {
  if (!autorizado()) return;
  if (!ganchos.enviarNuvem) return erro(400, "este modulo ainda nao envia ao Drive");
  if (!cfg.nuvem) return erro(400, "ligue o envio ao Drive e salve antes");
  if (!conectada) return erro(400, "sem Wi-Fi");
  pedidoNuvem = true;  // envia no loop, depois de responder
  responderOk();
}

static void tratarReiniciar() {
  if (!autorizado()) return;
  responderOk();
  reiniciar = true;
}

// Byte 3, 4 bits altos do começo do app: o tamanho de memória para o qual ele foi compilado
// (2 = 4 MB, 4 = 16 MB). Precisa alcançar a última partição desta placa e caber no chip.
bool imagemServeNestaPlaca(const uint8_t* cabecalho) {
  uint32_t fisica = 0, ultima = 0;
  if (esp_flash_get_physical_size(nullptr, &fisica) != ESP_OK) return true;  // sem como saber: deixa passar
  for (esp_partition_iterator_t i = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr); i;
       i = esp_partition_next(i)) {
    const esp_partition_t* p = esp_partition_get(i);
    if (p->address + p->size > ultima) ultima = p->address + p->size;
  }
  const uint32_t nova = 1UL << (20 + (cabecalho[3] >> 4));
  return nova >= ultima && nova <= fisica;
}

// Gravar pelo Wi-Fi: o app .bin vai para a outra partição; só depois de
// conferido o ESP passa a usar a versão nova. Se der errado, a atual continua.
static String erroAtualizacao;
static bool firmwareRecebido = false;
// Vai dentro do firmware: um módulo recusa o arquivo que tem a marca de outro (MarcaFirmware.h).
static const char MARCA[] __attribute__((used)) = "fw-ecossistema:" MODULO_CHAVE ";";
static LeitorDeMarca leitorDeMarca(MARCA);

static void receberFirmware() {
  HTTPUpload& up = web.upload();
  if (up.status == UPLOAD_FILE_START) {
    erroAtualizacao = "";
    firmwareRecebido = false;
    leitorDeMarca.reiniciar();
    if (!tokenIgual(token, web.header("X-Token").c_str())) {
      erroAtualizacao = "entre com a senha";
      return;
    }
    Serial.printf("[atualizar] recebendo %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) erroAtualizacao = "sem espaco para o firmware";
    return;
  }
  if (erroAtualizacao.length()) return;
  if (up.status == UPLOAD_FILE_WRITE) {
    // O app tem a marca E9 no início e a descrição do app (32 54 CD AB) no
    // byte 32. O arquivo "completo" começa pelo bootloader e não tem.
    if (up.totalSize == 0 && (up.currentSize < 36 || up.buf[0] != 0xE9 || up.buf[32] != 0x32 ||
                              up.buf[33] != 0x54 || up.buf[34] != 0xCD || up.buf[35] != 0xAB)) {
      erroAtualizacao = "arquivo errado: use o " MODULO_FIRMWARE_APP;
      Update.abort();
      return;
    }
    if (up.totalSize == 0 && !imagemServeNestaPlaca(up.buf)) {
      erroAtualizacao = "esse arquivo e para uma placa com outro tamanho de memoria";
      Update.abort();
      return;
    }
    leitorDeMarca.alimentar(up.buf, up.currentSize);
    if (leitorDeMarca.outro()[0]) {
      erroAtualizacao = String("esse arquivo e do ") + leitorDeMarca.outro() + ": use o " MODULO_FIRMWARE_APP;
      Update.abort();
      return;
    }
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      erroAtualizacao = "falha ao gravar";
      Update.abort();
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.end(true)) firmwareRecebido = true;
    else erroAtualizacao = "arquivo incompleto ou corrompido";
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    erroAtualizacao = "envio interrompido";
  }
}

static void tratarAtualizar() {
  if (!autorizado()) return;  // sem isto, um POST vazio reiniciava a placa
  const bool gravou = firmwareRecebido && !erroAtualizacao.length();
  firmwareRecebido = false;
  if (!gravou) return erro(400, erroAtualizacao.length() ? erroAtualizacao.c_str() : "nenhum arquivo recebido");
  responderOk();
  reiniciar = true;
}

// ---------------------------------------------------------------- início e loop
void iniciar(const Ganchos& g) {
  ganchos = g;
  carregar();
  nomeDaRede(ssidAp, sizeof(ssidAp), MODULO_PREFIXO_AP, cfg.nome);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);  // as tentativas são feitas em atender()
  WiFi.setHostname(MODULO_MDNS);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  ligarAp();
  conectarCasa();

  const char* cabecalhos[] = {"X-Token", "Cookie"};
  web.collectHeaders(cabecalhos, 2);
  web.on("/", HTTP_GET, tratarPagina);
  web.on("/api/estado", HTTP_GET, tratarEstado);
  web.on("/api/hora", HTTP_POST, tratarHora);
  web.on("/api/entrar", HTTP_POST, tratarEntrar);
  web.on("/api/config", HTTP_GET, tratarConfigGet);
  web.on("/api/config", HTTP_POST, tratarConfigPost);
  web.on("/api/historico", HTTP_GET, tratarHistorico);
  web.on("/api/nuvem", HTTP_POST, tratarNuvem);
  web.on("/api/reiniciar", HTTP_POST, tratarReiniciar);
  web.on("/api/atualizar", HTTP_POST, tratarAtualizar, receberFirmware);
  if (ganchos.rotas) ganchos.rotas(web);
  web.onNotFound(redirecionar);
  web.begin();
  Serial.printf("[rede] %s ligada - senha %s - http://%s/\n", ssidAp, cfg.senha_wifi,
                WiFi.softAPIP().toString().c_str());
}

static void cuidarDaCasa() {
  if (reconfigurar) {
    reconfigurar = false;
    delay(300);  // deixa a resposta sair
    MDNS.end();
    WiFi.disconnect(false);
    desligarAp();
    nomeDaRede(ssidAp, sizeof(ssidAp), MODULO_PREFIXO_AP, cfg.nome);
    ligarAp();
    conectarCasa();
    return;
  }
  if (!cfg.casa_nome[0]) return;
  const bool agoraConectada = WiFi.status() == WL_CONNECTED;
  if (agoraConectada && !conectada) {
    conectadaDesdeMs = millis();
    MDNS.end();
    if (MDNS.begin(MODULO_MDNS)) MDNS.addService("http", "tcp", 80);
    Serial.printf("[rede] Wi-Fi: http://%s ou http://%s.local\n", WiFi.localIP().toString().c_str(), MODULO_MDNS);
  }
  if (!agoraConectada && conectada) {
    MDNS.end();
    ultimaTentativaMs = semCasaDesdeMs = millis();
  }
  conectada = agoraConectada;

  if (conectada) {
    if (!horaFeita && cfg.ntp) {
      horaFeita = true;
      configTime(0, 0, "pool.ntp.org", "a.st1.ntp.br");  // a hora fica em UTC; o fuso é da página
    }
    const bool naHora = cfg.nuvem && horaValida() && agora() - ultimoEnvio >= cfg.nuvem_min * 60u &&
                        (!nuvemFalhou || millis() - falhaNuvemMs >= ESPERA_APOS_FALHA_MS);
    if (ganchos.enviarNuvem && (pedidoNuvem || naHora)) {
      pedidoNuvem = false;
      const char* e = ganchos.enviarNuvem();
      ultimoErroNuvem = e ? e : "";
      nuvemFalhou = e != nullptr;
      if (e) falhaNuvemMs = millis();
      else ultimoEnvio = agora();
    }
    if (apLigado && !cfg.ap_sempre && millis() - conectadaDesdeMs > 60000u) desligarAp();
    return;
  }
  // A casa caiu: a rede própria volta depois de 20 s, para não ficar sem acesso.
  if (!apLigado && millis() - semCasaDesdeMs > 20000u) ligarAp();
  // Procurar a rede atrapalha quem está na rede própria: tenta só a cada minuto.
  if (millis() - ultimaTentativaMs > (apLigado ? 60000u : 10000u)) {
    ultimaTentativaMs = millis();
    WiFi.reconnect();
  }
}

void atender() {
  if (apLigado) dns.processNextRequest();
  web.handleClient();
  cuidarDaCasa();
  if (reiniciar) {
    delay(500);
    ESP.restart();
  }
}

}  // namespace comum
