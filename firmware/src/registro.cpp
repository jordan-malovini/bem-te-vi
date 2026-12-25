// BEM-TE-VI - registro do clima na memória da placa, histórico e envio ao Drive.
//
// Mesmo formato do Sabiá (lib/Irrigacao/src/Registro.h, copiada dele), para o
// mesmo script do Drive e o mesmo painel lerem as duas estações:
//
//   /d/AAAAMMDD.csv   um arquivo por dia: linhas T (clima de cada intervalo),
//                     C (chuva de 10 min) e E (eventos)
//   /resumo.csv       uma linha por dia encerrado (alimenta Semana e Mês)
//   /raios.csv        uma linha por dia encerrado: "AAAA-MM-DD;raios;menor km"
//
// Cada raio vira uma linha "D;HH:MM;km;energia" no arquivo do dia (D de
// descarga; o R já é a rega do Sabiá). O leitor do Sabiá ignora a linha, e
// ela vai ao Drive junto com o resto. Até MAX_LINHAS_RAIO por dia; passando
// disso, o raio só conta no total.
//
// Grava no cartão microSD, se houver (opcional, mesmos pinos do Sabiá); sem
// cartão, na flash do ESP (LittleFS). Sem hora certa não há data, então nada é
// gravado até o relógio acertar (internet). Na flash, quando a memória enche,
// saem os dias mais antigos que já foram para o Drive (ou que têm mais de 60
// dias). No cartão ficam DIAS_NO_CARTAO dias.
//
// O envio ao Drive é o do Sabiá (src/drive.cpp de lá): cada dia encerrado vai
// para o Apps Script do sítio (comum/drive/Sitio.gs), que grava numa planilha por
// semana e responde {"ok":true}. O dia só conta como enviado com essa resposta.

#include "registro.h"

#include <FS.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <WiFiClientSecure.h>
#include <time.h>

#include <algorithm>
#include <vector>

#include "Agenda.h"
#include "Raio.h"
#include "Base.h"
#include "pinos.h"

using sabia::HoraClima;
using sabia::RegistroDia;
using sabia::ResumoDia;
using sabia::TAMANHO_LINHA;

namespace bemtevi {

constexpr uint8_t MAX_RESUMOS = 31;
constexpr uint32_t DIAS_2000 = 10957;  // dias de 01/01/1970 a 01/01/2000
constexpr uint16_t INTERVALO_CLIMA_MIN = 10;
constexpr uint8_t USO_LIMPAR_PCT = 80, USO_ALVO_PCT = 65;
constexpr size_t TAMANHO_MAX_ARQUIVO = 60000;
constexpr uint16_t ESPERA_DRIVE_MS = 45000;  // o Apps Script pode demorar
constexpr uint8_t DIAS_POR_ENVIO = 7;
static const char* const ARQUIVO_RESUMO = "/resumo.csv";
static const char* const ARQUIVO_RAIOS = "/raios.csv";
constexpr uint16_t MAX_LINHAS_RAIO = 1000;  // ~20 bytes cada: o dia não passa do limite do Drive
constexpr uint32_t DIAS_NO_CARTAO = 365;

static SPIClass spiCartao(HSPI);
static fs::FS* arquivos = &LittleFS;
static bool noCartao = false;

static bool temArquivos = false, falhaDeGravacao = false;
static RegistroDia hoje;
static bool diaAberto = false;
static uint16_t minutoAtual = 0;
static uint8_t ultimoIntervalo = 0, ultimoBloco = 0;
static uint32_t pulsosVistos = 0;
static bool pulsosSincronizados = false;
static float chuvaPendenteMm = 0;
static HoraClima blocoClima;
static uint16_t leiturasDoBloco = 0;
static ResumoDia resumos[MAX_RESUMOS];
static uint8_t nResumos = 0;
static char ultimoErroDrive[64] = "";
static RaiosDoDia raiosHoje;
static uint16_t linhasRaioHoje = 0;
static size_t diasContados = 0;   // para o /api/estado: contar os arquivos demora (no cartão, muito)
static uint32_t contadosEmMs = 0;  // 0 = contar de novo

// ---------------------------------------------------------------- datas

static void dataDeDias(uint32_t dias, char saida[11]) {
  time_t t = static_cast<time_t>(dias + DIAS_2000) * 86400;
  struct tm tm;
  gmtime_r(&t, &tm);
  snprintf(saida, 11, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

static int32_t localAgora() { return static_cast<int32_t>(comum::agora()) + comum::config().fuso_min * 60; }
// Início do dia (hora local) em segundos UTC, para os pontos do gráfico.
static uint32_t inicioDoDia(uint32_t dia) { return (dia + DIAS_2000) * 86400 - comum::config().fuso_min * 60; }
static uint32_t diaDe(uint32_t utc) {
  const int32_t local = static_cast<int32_t>(utc) + comum::config().fuso_min * 60;
  return local / 86400 > static_cast<int32_t>(DIAS_2000) ? local / 86400 - DIAS_2000 : 0;
}

static void caminhoDoDia(uint32_t dia, char saida[20]) {
  char data[11];
  dataDeDias(dia, data);
  snprintf(saida, 20, "/d/%.4s%.2s%.2s.csv", data, data + 5, data + 8);
}

static bool diaDoNome(const char* nome, uint32_t& dia) {
  const char* base = strrchr(nome, '/');
  base = base == nullptr ? nome : base + 1;
  if (strlen(base) < 8) return false;
  int ano = 0, mes = 0, d = 0;
  if (sscanf(base, "%4d%2d%2d", &ano, &mes, &d) != 3 || ano < 2000 || mes < 1 || mes > 12 || d < 1 || d > 31) return false;
  dia = sabia::diasDesde2000(ano, mes, d);
  return true;
}

// ---------------------------------------------------------------- arquivos

static void acrescentar(const char* caminho, const char* linha) {
  if (!temArquivos || linha[0] == 0) return;
  File f = arquivos->open(caminho, FILE_APPEND);
  if (!f) {
    falhaDeGravacao = true;
    return;
  }
  falhaDeGravacao = f.println(linha) == 0;
  f.close();
}

static void gravarNoDia(const char* linha) {
  char caminho[20];
  caminhoDoDia(hoje.dia(), caminho);
  acrescentar(caminho, linha);
}

static bool lerLinha(File& f, char* linha, size_t tamanho) {
  if (!f.available()) return false;
  size_t n = f.readBytesUntil('\n', linha, tamanho - 1);
  linha[n] = 0;
  if (n > 0 && linha[n - 1] == '\r') linha[n - 1] = 0;
  return true;
}

static void relerDia(uint32_t dia, RegistroDia& registro) {
  registro.iniciar(dia);
  if (!temArquivos) return;
  char caminho[20], linha[TAMANHO_LINHA];
  caminhoDoDia(dia, caminho);
  File f = arquivos->open(caminho, FILE_READ);
  if (!f) return;
  while (lerLinha(f, linha, sizeof(linha))) registro.aplicarLinha(linha);
  f.close();
}

// Raios gravados no arquivo do dia (para recomeçar a contagem depois de religar).
static void contarRaios(uint32_t dia, RaiosDoDia& total, uint16_t* linhas = nullptr) {
  total = RaiosDoDia();
  if (linhas) *linhas = 0;
  if (!temArquivos) return;
  char caminho[20], linha[TAMANHO_LINHA];
  caminhoDoDia(dia, caminho);
  File f = arquivos->open(caminho, FILE_READ);
  if (!f) return;
  uint16_t minuto;
  uint8_t km;
  uint32_t energia;
  while (lerLinha(f, linha, sizeof(linha)))
    if (lerLinhaRaio(linha, minuto, km, energia)) {
      total.somar(km);
      if (linhas) (*linhas)++;
    }
  f.close();
}

static void gravarRaiosDoDia(uint32_t dia, const RaiosDoDia& r) {
  char data[11], linha[40];
  dataDeDias(dia, data);
  snprintf(linha, sizeof(linha), "%s;%u;%u", data, static_cast<unsigned>(r.quantos), static_cast<unsigned>(r.menorKm));
  acrescentar(ARQUIVO_RAIOS, linha);
}

static void carregarResumos(uint32_t diaDeHoje) {
  nResumos = 0;
  if (!temArquivos) return;
  File f = arquivos->open(ARQUIVO_RESUMO, FILE_READ);
  if (!f) return;
  const size_t interesse = static_cast<size_t>(MAX_RESUMOS + 4) * 110;
  char linha[TAMANHO_LINHA];
  if (f.size() > interesse) {
    f.seek(f.size() - interesse);
    lerLinha(f, linha, sizeof(linha));  // descarta a linha cortada
  }
  while (lerLinha(f, linha, sizeof(linha))) {
    ResumoDia r;
    if (!sabia::lerResumo(linha, r) || r.dia >= diaDeHoje) continue;
    uint8_t pos = nResumos;
    for (uint8_t i = 0; i < nResumos; i++) if (resumos[i].dia == r.dia) pos = i;  // data repetida: fica a mais nova
    if (pos == nResumos) {
      if (nResumos == MAX_RESUMOS) {
        memmove(&resumos[0], &resumos[1], sizeof(ResumoDia) * (MAX_RESUMOS - 1));
        pos = MAX_RESUMOS - 1;
      } else {
        nResumos++;
      }
    }
    resumos[pos] = r;
  }
  f.close();
}

static std::vector<uint32_t> diasGuardados() {
  std::vector<uint32_t> dias;
  File pasta = arquivos->open("/d");
  if (!pasta || !pasta.isDirectory()) return dias;
  for (File f = pasta.openNextFile(); f; f = pasta.openNextFile()) {
    uint32_t dia;
    if (diaDoNome(f.name(), dia)) dias.push_back(dia);
    f.close();
  }
  pasta.close();
  std::sort(dias.begin(), dias.end());
  return dias;
}

static uint32_t diaEnviado() {
  Preferences p;
  p.begin("registro", true);
  const uint32_t d = p.getULong("driveDia", 0);
  p.end();
  return d;
}

// Só a flash é medida: no cartão a conta varre a tabela inteira e demora segundos.
static int usoPct() {
  if (noCartao) return -1;
  const size_t total = LittleFS.totalBytes();
  return total ? static_cast<int>(LittleFS.usedBytes() * 100 / total) : -1;
}

// Memória quase cheia: apaga os dias mais antigos que já podem sair.
static void abrirEspaco(uint32_t diaDeHoje) {
  if (!temArquivos) return;
  const uint32_t enviadoAte = comum::config().nuvem ? diaEnviado() : UINT32_MAX;
  if (noCartao) {  // cartão: espaço de sobra, o limite é a idade
    for (uint32_t dia : diasGuardados()) {
      if (dia + DIAS_NO_CARTAO >= diaDeHoje) break;
      if (dia > enviadoAte && dia + DIAS_NO_CARTAO + 60 >= diaDeHoje) continue;
      char caminho[20];
      caminhoDoDia(dia, caminho);
      arquivos->remove(caminho);
    }
    return;
  }
  if (usoPct() < USO_LIMPAR_PCT) return;
  for (uint32_t dia : diasGuardados()) {
    if (usoPct() <= USO_ALVO_PCT || dia >= diaDeHoje) break;
    if (dia > enviadoAte && dia + 60 >= diaDeHoje) continue;  // ainda não foi para o Drive
    char caminho[20];
    caminhoDoDia(dia, caminho);
    arquivos->remove(caminho);
  }
  // O resumo cresce ~110 bytes por dia; se ainda falta espaço, fica só o último ano.
  File f = arquivos->open(ARQUIVO_RESUMO, FILE_READ);
  if (f && f.size() > 400UL * 110 && usoPct() > USO_ALVO_PCT) {
    std::vector<String> ultimas;
    char linha[TAMANHO_LINHA];
    while (lerLinha(f, linha, sizeof(linha))) {
      ultimas.push_back(linha);
      if (ultimas.size() > 365) ultimas.erase(ultimas.begin());
    }
    f.close();
    File g = arquivos->open(ARQUIVO_RESUMO, FILE_WRITE);
    for (const String& l : ultimas) g.println(l);
    g.close();
  } else if (f) {
    f.close();
  }
}

// ---------------------------------------------------------------- dia a dia

static void fecharIntervalo() {
  if (chuvaPendenteMm <= 0) return;
  char linha[TAMANHO_LINHA];
  hoje.chuva(static_cast<uint16_t>(ultimoIntervalo * 10), chuvaPendenteMm, linha);
  gravarNoDia(linha);
  chuvaPendenteMm = 0;
}

static void fecharBloco() {
  if (leiturasDoBloco == 0) return;
  char linha[TAMANHO_LINHA];
  hoje.clima(static_cast<uint16_t>(ultimoBloco * INTERVALO_CLIMA_MIN), blocoClima, linha);
  gravarNoDia(linha);
  blocoClima = HoraClima();
  leiturasDoBloco = 0;
}

static void gravarResumo(const RegistroDia& dia) {
  char linha[TAMANHO_LINHA];
  sabia::formatarResumo(dia.resumo(NAN), linha);  // sem balanço hídrico: ET0 fica vazia
  acrescentar(ARQUIVO_RESUMO, linha);
}

static void abrirDia(uint32_t dia, uint16_t minuto) {
  Preferences p;
  p.begin("registro", false);
  const uint32_t ultimo = p.getULong("regDia", 0);
  if (!diaAberto && ultimo != 0 && ultimo < dia) {  // desligado na virada: fecha o dia esquecido
    static RegistroDia antigo;
    relerDia(ultimo, antigo);
    gravarResumo(antigo);
    RaiosDoDia raios;
    contarRaios(ultimo, raios);
    gravarRaiosDoDia(ultimo, raios);
  }
  if (ultimo != dia) p.putULong("regDia", dia);
  p.end();
  diaAberto = true;
  ultimoIntervalo = static_cast<uint8_t>(minuto / 10);
  ultimoBloco = static_cast<uint8_t>(minuto / INTERVALO_CLIMA_MIN);
  blocoClima = HoraClima();
  leiturasDoBloco = 0;
  relerDia(dia, hoje);
  contarRaios(dia, raiosHoje, &linhasRaioHoje);
  carregarResumos(dia);
  contadosEmMs = 0;
}

void registroIniciar() {
  spiCartao.begin(PINO_SD_SCK, PINO_SD_MISO, PINO_SD_MOSI, PINO_SD_CS);
  if (SD.begin(PINO_SD_CS, spiCartao, 4000000)) {  // cartão é opcional
    arquivos = &SD;
    noCartao = temArquivos = true;
  } else {
    arquivos = &LittleFS;
    temArquivos = LittleFS.begin(true);  // formata na primeira vez
  }
  if (temArquivos && !arquivos->exists("/d")) arquivos->mkdir("/d");
  Serial.printf("[registro] %s\n", noCartao ? "gravando no cartao SD" : temArquivos ? "sem cartao, gravando na memoria da placa" : "sem onde gravar");
}

void registroTick(uint32_t pulsosChuva, float mmPorBasculada) {
  if (!pulsosSincronizados) {
    pulsosVistos = pulsosChuva;
    pulsosSincronizados = true;
  }
  chuvaPendenteMm += (pulsosChuva - pulsosVistos) * mmPorBasculada;
  pulsosVistos = pulsosChuva;
  if (!comum::horaValida()) return;

  const int32_t local = localAgora();
  const uint32_t dia = static_cast<uint32_t>(local / 86400) - DIAS_2000;
  const uint16_t minuto = static_cast<uint16_t>(local % 86400 / 60);
  if (!diaAberto) {
    abrirDia(dia, minuto);
  } else if (dia != hoje.dia()) {
    fecharIntervalo();
    fecharBloco();
    gravarResumo(hoje);
    gravarRaiosDoDia(hoje.dia(), raiosHoje);
    abrirDia(dia, minuto);
    abrirEspaco(dia);
  }
  minutoAtual = minuto;
  if (minuto / 10 != ultimoIntervalo) {
    fecharIntervalo();
    ultimoIntervalo = static_cast<uint8_t>(minuto / 10);
  }
  if (minuto / INTERVALO_CLIMA_MIN != ultimoBloco) {
    fecharBloco();
    ultimoBloco = static_cast<uint8_t>(minuto / INTERVALO_CLIMA_MIN);
  }
}

void registroLeitura(const sabia::Leitura& leitura) {
  if (!diaAberto) return;
  sabia::acumular(blocoClima, leitura, leiturasDoBloco);
  hoje.temperatura(minutoAtual, leitura.tempC);
}

static void registrarEvento(const char* texto) {
  if (!diaAberto) return;
  char linha[TAMANHO_LINHA];
  hoje.evento(minutoAtual, texto, linha);
  gravarNoDia(linha);
}

void registroRaio(uint8_t km, uint32_t energia) {
  if (!diaAberto || km == 0) return;
  raiosHoje.somar(km);
  if (linhasRaioHoje >= MAX_LINHAS_RAIO) return;
  char linha[40];
  formatarLinhaRaio(linha, sizeof(linha), minutoAtual, km, energia);
  gravarNoDia(linha);
  linhasRaioHoje++;
}

uint16_t registroRaiosHoje() { return diaAberto ? raiosHoje.quantos : 0; }

float registroChuvaHojeMm() { return (diaAberto ? hoje.chuvaMm() : 0) + chuvaPendenteMm; }

void registroEstado(JsonObject e) {
  JsonObject r = e["registro"].to<JsonObject>();
  r["ok"] = temArquivos && !falhaDeGravacao;
  r["cartao"] = noCartao;
  r["uso_pct"] = temArquivos ? usoPct() : -1;
  if (temArquivos && (contadosEmMs == 0 || millis() - contadosEmMs > 10UL * 60UL * 1000UL)) {
    diasContados = diasGuardados().size();
    contadosEmMs = millis() | 1;
  }
  r["dias"] = temArquivos ? diasContados : 0;
  if (ultimoErroDrive[0]) r["erro_drive"] = ultimoErroDrive;
}

// ---------------------------------------------------------------- histórico

// Valor de uma fatia de 10 min (0 a 143) ou de um dia inteiro, x10. NAN = sem dado.
static float daFatia(const RegistroDia& d, const char* serie, uint8_t f) {
  if (!strcmp(serie, "temperatura")) return d.tempMaxFatiaC(f);
  if (!strcmp(serie, "temperatura_min")) return d.tempMinFatiaC(f);
  if (!strcmp(serie, "umidade")) return d.umidadeFatiaPct(f);
  if (!strcmp(serie, "pressao")) return d.pressaoFatiaHpa(f);
  if (!strcmp(serie, "luz")) return d.luxFatia(f);
  if (!strcmp(serie, "chuva")) return d.chuvaFatiaMm(f);
  if (!strcmp(serie, "vento")) return d.ventoFatiaMs(f);
  if (!strcmp(serie, "rajada")) return d.rajadaFatiaMs(f);
  return NAN;
}

static float doResumo(const ResumoDia& r, const char* serie) {
  if (!strcmp(serie, "temperatura")) return r.tempMaxC;
  if (!strcmp(serie, "temperatura_min")) return r.tempMinC;
  if (!strcmp(serie, "umidade")) return r.umidadePct;
  if (!strcmp(serie, "pressao")) return r.pressaoHpa;
  if (!strcmp(serie, "luz")) return r.luxMax;
  if (!strcmp(serie, "chuva")) return r.chuvaMm;
  if (!strcmp(serie, "vento")) return r.ventoMs;
  if (!strcmp(serie, "rajada")) return r.rajadaMaxMs;
  return NAN;
}

static void ponto(JsonArray pontos, uint32_t t, float v) {
  if (isnan(v)) return;
  JsonArray p = pontos.add<JsonArray>();
  p.add(t);
  p.add(static_cast<int32_t>(lroundf(v * 10)));
}

// Raios: "raio" = um ponto por raio (km), só para até 3 dias; "raios" = quantos por
// dia e "raio_min" = o mais perto do dia (km), de /raios.csv e da memória (hoje).
static void historicoRaios(const char* serie, uint32_t desde, uint32_t ate, JsonArray pontos) {
  const uint32_t d0 = diaDe(desde), d1 = diaDe(ate);
  if (!strcmp(serie, "raio")) {
    if (d1 - d0 > 2 || !temArquivos) return;
    char caminho[20], linha[TAMANHO_LINHA];
    uint16_t minuto;
    uint8_t km;
    uint32_t energia;
    for (uint32_t dia = d0; dia <= d1 && dia <= hoje.dia(); dia++) {
      caminhoDoDia(dia, caminho);
      File f = arquivos->open(caminho, FILE_READ);
      if (!f) continue;
      while (lerLinha(f, linha, sizeof(linha))) {
        if (!lerLinhaRaio(linha, minuto, km, energia)) continue;
        const uint32_t t = inicioDoDia(dia) + minuto * 60u;
        if (t >= desde && t <= ate) ponto(pontos, t, km);
      }
      f.close();
    }
    return;
  }
  const bool menor = !strcmp(serie, "raio_min");
  auto dia = [&](uint32_t d, const RaiosDoDia& r) {
    const uint32_t t = inicioDoDia(d) + 43200;
    if (t < desde || t > ate) return;
    if (!menor) ponto(pontos, t, r.quantos);
    else if (r.menorKm) ponto(pontos, t, r.menorKm);
  };
  if (temArquivos) {
    File f = arquivos->open(ARQUIVO_RAIOS, FILE_READ);
    char linha[TAMANHO_LINHA];
    while (f && lerLinha(f, linha, sizeof(linha))) {
      int ano, mes, d;
      unsigned quantos, km;
      if (sscanf(linha, "%4d-%2d-%2d;%u;%u", &ano, &mes, &d, &quantos, &km) != 5) continue;
      const uint32_t n = sabia::diasDesde2000(ano, mes, d);
      if (n < d0 || n > d1 || n >= hoje.dia()) continue;
      RaiosDoDia r;
      r.quantos = static_cast<uint16_t>(quantos);
      r.menorKm = static_cast<uint8_t>(km);
      dia(n, r);
    }
    if (f) f.close();
  }
  dia(hoje.dia(), raiosHoje);
}

void registroHistorico(const char* serie, uint32_t desde, uint32_t ate, JsonArray pontos) {
  if (!diaAberto || ate <= desde) return;
  if (!strncmp(serie, "raio", 4)) {
    historicoRaios(serie, desde, ate, pontos);
    return;
  }
  const uint32_t d0 = diaDe(desde), d1 = diaDe(ate);
  if (d1 - d0 <= 2) {  // Dia: de 10 em 10 min
    static RegistroDia outro;
    for (uint32_t dia = d0; dia <= d1 && dia <= hoje.dia(); dia++) {
      const RegistroDia* r = &hoje;
      if (dia != hoje.dia()) {
        relerDia(dia, outro);
        r = &outro;
      }
      for (uint8_t f = 0; f < sabia::FATIAS_DIA; f++) {
        const uint32_t t = inicioDoDia(dia) + f * 600u;
        if (t >= desde && t <= ate) ponto(pontos, t, daFatia(*r, serie, f));
      }
    }
    return;
  }
  // Semana e Mês: um ponto por dia (máxima da temperatura, chuva do dia, médias do resto)
  for (uint8_t i = 0; i < nResumos; i++) {
    const uint32_t t = inicioDoDia(resumos[i].dia) + 43200;
    if (t >= desde && t <= ate) ponto(pontos, t, doResumo(resumos[i], serie));
  }
  const uint32_t t = inicioDoDia(hoje.dia()) + 43200;
  if (t >= desde && t <= ate) ponto(pontos, t, doResumo(hoje.resumo(NAN), serie));
}

// /historico.csv: todos os dias guardados, no mesmo leiaute da planilha do Drive.
static void tratarCsv() {
  WebServer& s = comum::servidor();
  s.sendHeader("Content-Disposition", "attachment; filename=\"bem-te-vi.csv\"");
  s.setContentLength(CONTENT_LENGTH_UNKNOWN);
  s.send(200, "text/csv; charset=utf-8", "");
  s.sendContent("dia;tipo;hora;valor1;valor2;valor3;valor4;valor5;valor6;valor7\n");
  if (!temArquivos) return;
  char caminho[20], data[11], linha[TAMANHO_LINHA], saida[TAMANHO_LINHA + 16];
  for (uint32_t dia : diasGuardados()) {
    caminhoDoDia(dia, caminho);
    dataDeDias(dia, data);
    File f = arquivos->open(caminho, FILE_READ);
    if (!f) continue;
    while (lerLinha(f, linha, sizeof(linha))) {
      if (!linha[0]) continue;
      snprintf(saida, sizeof(saida), "%s;%s\n", data, linha);
      s.sendContent(saida);
    }
    f.close();
  }
}

void registroRotas(WebServer& s) { s.on("/historico.csv", HTTP_GET, tratarCsv); }

// ---------------------------------------------------------------- Drive

enum class LeituraDia { Ok, Pular, Depois };  // Depois = falhou agora (memória): tenta de novo

static LeituraDia lerDia(uint32_t dia, String& conteudo) {
  conteudo = "";
  char caminho[20];
  caminhoDoDia(dia, caminho);
  File f = arquivos->open(caminho, FILE_READ);
  if (!f) return LeituraDia::Depois;
  const size_t tamanho = f.size();
  if (tamanho == 0 || tamanho > TAMANHO_MAX_ARQUIVO) {  // vazio ou grande demais: não vai nunca
    f.close();
    return LeituraDia::Pular;
  }
  if (!conteudo.reserve(tamanho + 1)) {
    f.close();
    return LeituraDia::Depois;
  }
  char bloco[257];
  while (f.available()) {
    const size_t n = f.readBytes(bloco, sizeof(bloco) - 1);
    if (n == 0) break;
    bloco[n] = 0;
    conteudo += bloco;
  }
  const bool parou = f.available();  // a leitura falhou no meio
  f.close();
  return !parou && conteudo.length() ? LeituraDia::Ok : LeituraDia::Depois;
}

// Igual ao Sabiá: POST com o arquivo do dia, redirecionamento seguido à mão.
static bool transmitir(uint32_t dia, const String& conteudo) {
  const String url = comum::config().nuvem_url;
  char data[11];
  dataDeDias(dia, data);
  const String destino = url + (url.indexOf('?') < 0 ? "?dia=" : "&dia=") + data + comum::identificacaoNuvem("bemtevi");
  String confirmacao, resposta;
  int codigo;
  {
    WiFiClientSecure cliente;
    cliente.setInsecure();  // o ESP não guarda as autoridades do Google
    HTTPClient http;
    // A biblioteca repetiria no GET o Content-Length do POST, sem corpo, e o Google recusa.
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setTimeout(ESPERA_DRIVE_MS);
    if (!http.begin(cliente, destino)) {
      snprintf(ultimoErroDrive, sizeof(ultimoErroDrive), "endereco invalido");
      return false;
    }
    http.addHeader("Content-Type", "text/plain; charset=utf-8");
    codigo = http.POST(conteudo);
    if (codigo == 302 || codigo == 303) confirmacao = http.getLocation();
    else if (codigo > 0) resposta = http.getString();
    http.end();
  }
  if (confirmacao.length() > 0) {  // o script já gravou; a resposta fica em outro endereço
    WiFiClientSecure cliente;
    cliente.setInsecure();
    HTTPClient http;
    http.setTimeout(ESPERA_DRIVE_MS);
    if (!http.begin(cliente, confirmacao)) {
      snprintf(ultimoErroDrive, sizeof(ultimoErroDrive), "endereco de confirmacao invalido");
      return false;
    }
    codigo = http.GET();
    if (codigo > 0) resposta = http.getString();
    http.end();
  }
  if (codigo != 200) {
    snprintf(ultimoErroDrive, sizeof(ultimoErroDrive), "sem resposta do Drive (codigo %d)", codigo);
    return false;
  }
  if (resposta.indexOf("\"ok\":true") < 0) {
    snprintf(ultimoErroDrive, sizeof(ultimoErroDrive), "o script nao confirmou o envio");
    return false;
  }
  ultimoErroDrive[0] = 0;
  return true;
}

// Chamado pela base comum na hora marcada ou no botão "Enviar agora": manda os
// dias encerrados que faltam (até 7 por vez) e depois o de hoje até agora, este
// sem marcar como enviado (depois da meia-noite ele vai inteiro e o script troca as linhas).
const char* registroEnviarNuvem() {
  static uint32_t diaQueFalhou = 0, desistidoAte = 0;
  static uint8_t falhasDoDia = 0;
  if (!diaAberto) return "sem hora certa ainda";
  if (comum::config().nuvem_url[0] == 0) return "falta o endereco do Apps Script";
  uint32_t enviado = diaEnviado();
  const uint32_t primeiro = std::max<uint32_t>(enviado + 1, hoje.dia() > 60 ? hoje.dia() - 60 : 1);
  uint8_t mandados = 0;
  String conteudo;
  for (uint32_t dia : diasGuardados()) {
    if (dia < primeiro || dia <= desistidoAte || dia >= hoje.dia() || mandados >= DIAS_POR_ENVIO) continue;
    const LeituraDia lido = lerDia(dia, conteudo);
    if (lido == LeituraDia::Depois) {
      if (dia != diaQueFalhou) {
        diaQueFalhou = dia;
        falhasDoDia = 0;
      }
      if (++falhasDoDia <= 5) return "nao deu para ler o registro agora";  // este dia vai na proxima vez
      // Falha sempre: fica de lado até reiniciar, para não segurar os dias seguintes.
      desistidoAte = dia;
      registrarEvento("Um dia do registro nao pode ser lido e nao foi para o Drive");
      continue;
    }
    if (lido == LeituraDia::Pular) continue;
    if (!transmitir(dia, conteudo)) return ultimoErroDrive;
    mandados++;
    enviado = dia;
    Preferences p;
    p.begin("registro", false);
    p.putULong("driveDia", dia);
    p.end();
    char data[11], texto[48];
    dataDeDias(dia, data);
    snprintf(texto, sizeof(texto), "Registro de %s enviado ao Drive", data);
    registrarEvento(texto);
  }
  if (mandados < DIAS_POR_ENVIO && lerDia(hoje.dia(), conteudo) == LeituraDia::Ok && !transmitir(hoje.dia(), conteudo))
    return ultimoErroDrive;
  return nullptr;
}

}  // namespace bemtevi
