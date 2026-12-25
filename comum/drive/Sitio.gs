/**
 * SÍTIO - o ÚNICO script que recebe os dados de todos os módulos e grava no Google Drive.
 *
 * Um endereço só, colado em Ajustes > Nuvem de todos os módulos (Ninho, Bem-te-vi, Sabiá Lite,
 * João-de-Barro e, se quiser, o Sabiá). Cada módulo diz quem é no endereço (?modulo=tipo&nome=Nome)
 * e o script grava na pasta dele, dentro da pasta "SITIO":
 *
 *   SITIO/
 *     BEM-TE-VI/      "BEM-TE-VI <nome> 2026-S50"   (uma planilha por semana)
 *     SABIA-LITE/     "SABIA-LITE <nome> 2026-S50"
 *     SABIA/          "SABIA <nome> 2026-S50"
 *     JOAO DE BARRO/  "JOAO DE BARRO 2026-12"       (uma por mês, todos os pontos juntos)
 *     NINHO/          "NINHO 2026-12"               (o resumo do Ninho)
 *
 * Se a pasta de um módulo já existir solta no Drive (dos scripts antigos, um por módulo),
 * o script continua usando ela: nada do que já foi gravado se perde.
 *
 * Formatos (os mesmos dos scripts antigos, que continuam valendo):
 *   - Bem-te-vi, Sabiá Lite, Sabiá: ?dia=AAAA-MM-DD, o arquivo do dia, linhas "T;HH:MM;v1;v2...".
 *     Reenviar o mesmo dia troca as linhas daquele dia (não duplica).
 *   - João-de-Barro: ?ponto=Nome, linhas "AAAA-MM-DD;HH:MM;umidade;sensor_mV;bateria_mV".
 *     Não duplica: vale ponto + dia + hora. O Ninho manda pelo mesmo caminho as leituras dos
 *     João-de-Barro que só falam com ele pelo rádio, e as repetidas são ignoradas.
 *   - Ninho: ?dia=AAAA-MM-DD, linhas "HH:MM;modulo;serie=valor;...".
 *
 * Também: GET sem nada = está no ar; GET ?conferir=1 = conferência dos últimos 14 dias
 * (quantas linhas cada pasta recebeu por dia), usada pela guia Histórico do Ninho.
 *
 * E-mail de alerta (opcional, hoje usado pelo Sabiá Lite; rode instalarAlertas uma vez):
 *   - POST ?modulo=tipo&alerta=1 com o texto no corpo: manda o texto por e-mail;
 *   - POST ?modulo=tipo&vivo=1: sinal de vida, a cada 30 min. Se parar por HORAS_SEM_SINAL,
 *     sai um e-mail, e outro quando voltar. ?vivo=0 desliga essa conferência.
 *
 * Instalar: comum/drive/README.md. Publicar como App da Web, "Executar como: Eu",
 * "Quem pode acessar: Qualquer pessoa". O painel (Painel.gs) é um projeto à parte, "Somente eu".
 */

const RAIZ = "SITIO";
const EMAIL_DESTINO = "";  // alertas; vazio: o e-mail da conta que publicou o script
const HORAS_SEM_SINAL = 3;
const MAX_ALERTAS_POR_DIA = 12;  // por módulo
const FUSO = "America/Sao_Paulo";
const NOMES = { bemtevi: "Bem-te-vi", sabialite: "Sabiá Lite", sabia: "Sabiá", joaodebarro: "João-de-Barro", ninho: "Ninho" };
const TIPOS = {
  bemtevi: { pasta: "BEM-TE-VI", formato: "dia" },
  sabialite: { pasta: "SABIA-LITE", formato: "dia" },
  sabia: { pasta: "SABIA", formato: "dia" },
  joaodebarro: { pasta: "JOAO DE BARRO", formato: "ponto" },
  ninho: { pasta: "NINHO", formato: "ninho" }
};
const CAB_DIA = ["dia", "tipo", "hora", "valor1", "valor2", "valor3", "valor4", "valor5", "valor6", "valor7"];
const CAB_PONTO = ["ponto", "dia", "hora", "umidade_pct", "sensor_mV", "bateria_mV"];
const CAB_NINHO = ["dia", "hora", "modulo", "serie", "valor"];
const LETRAS = { C: "chuva", T: "clima", R: "rega", E: "evento", D: "raio" };
const DIAS_CONFERIDOS = 14;

function doPost(e) {
  const trava = LockService.getScriptLock();
  try {
    trava.waitLock(20000);
    const p = (e && e.parameter) || {};
    const texto = (e && e.postData && e.postData.contents) || "";
    const tipo = descobrirTipo(p, texto);
    if (!tipo) return responder({ ok: false, erro: "falta ?modulo= no endereço (atualize o firmware do módulo)" });
    const nome = limparNome(p.nome);
    if (p.vivo !== undefined) return responder(receberSinal(tipo, nome, p.vivo !== "0"));
    if (p.alerta !== undefined) return responder(receberAlerta(tipo, nome, texto));
    let r;
    if (TIPOS[tipo].formato === "ponto") r = gravarPontos(p.ponto || nome || "Ponto", texto, p);
    else if (TIPOS[tipo].formato === "ninho") r = gravarNinho(p.dia, texto);
    else r = gravarDia(tipo, nome, p.dia, texto);
    if (r.ok) {
      anotarModulo(tipo, nome || p.ponto || "");
      registrarContato(tipo, nome);
    }
    return responder(r);
  } catch (erro) {
    return responder({ ok: false, erro: String(erro) });
  } finally {
    trava.releaseLock();
  }
}

function doGet(e) {
  const p = (e && e.parameter) || {};
  if (p.conferir) return responder(conferir());
  pastaRaiz();  // já cria a pasta SITIO na primeira visita
  return responder({ ok: true, servico: "SITIO", modulos: modulosConhecidos() });
}

function responder(objeto) {
  return ContentService.createTextOutput(JSON.stringify(objeto)).setMimeType(ContentService.MimeType.JSON);
}

// Firmware novo manda ?modulo=; o antigo do João-de-Barro manda ?ponto= e o do Ninho tem
// linhas "HH:MM;modulo;serie=valor". Bem-te-vi e Sabiá Lite antigos não dá para separar: pedem o firmware novo.
function descobrirTipo(p, texto) {
  const m = String(p.modulo || "").toLowerCase();
  if (TIPOS[m]) return m;
  if (p.ponto) return "joaodebarro";
  const primeira = texto.split(/\r?\n/).filter(String)[0] || "";
  if (/^\d\d:\d\d;[^;]+;[^;=]+=/.test(primeira)) return "ninho";
  return null;
}

function limparNome(n) {
  return String(n || "").replace(/[\\/:*?"<>|]/g, " ").replace(/\s+/g, " ").trim().slice(0, 40);
}

// ---- Pastas e planilhas

function pastaRaiz() {
  const it = DriveApp.getFoldersByName(RAIZ);
  return it.hasNext() ? it.next() : DriveApp.createFolder(RAIZ);
}

// A pasta do tipo: dentro de SITIO, ou a antiga solta no Drive, se já existir
function pastaDoTipo(tipo, criar) {
  const nome = TIPOS[tipo].pasta;
  const raiz = pastaRaiz();
  const dentro = raiz.getFoldersByName(nome);
  if (dentro.hasNext()) return dentro.next();
  const soltas = DriveApp.getFoldersByName(nome);
  while (soltas.hasNext()) {
    const f = soltas.next();
    const pais = f.getParents();
    if (!pais.hasNext() || pais.next().getId() !== raiz.getId()) return f;
  }
  return criar ? raiz.createFolder(nome) : null;
}

function planilha(pasta, nome) {
  const it = pasta.getFilesByName(nome);
  if (it.hasNext()) return SpreadsheetApp.open(it.next());
  const s = SpreadsheetApp.create(nome);
  DriveApp.getFileById(s.getId()).moveTo(pasta);
  return s;
}

function abaCom(pl, cabecalho, colunasTexto) {
  const aba = pl.getSheets()[0];
  if (aba.getLastRow() === 0) {
    aba.appendRow(cabecalho);
    aba.setFrozenRows(1);
    aba.getRange(colunasTexto).setNumberFormat("@");  // dia e hora como texto, para comparar ao reenviar
  }
  return aba;
}

// Semana ISO: "2026-S50"
function anoSemana(dia) {
  const p = dia.split("-").map(Number);
  const d = new Date(Date.UTC(p[0], p[1] - 1, p[2]));
  const dds = d.getUTCDay() || 7;
  d.setUTCDate(d.getUTCDate() + 4 - dds);
  const semana = Math.ceil(((d - new Date(Date.UTC(d.getUTCFullYear(), 0, 1))) / 86400000 + 1) / 7);
  return d.getUTCFullYear() + "-S" + (semana < 10 ? "0" : "") + semana;
}

// Apaga as linhas de um dia (coluna `col`, de 1), de baixo para cima, em blocos
function apagarDia(aba, dia, col) {
  const ultima = aba.getLastRow();
  if (ultima < 2) return;
  const dias = aba.getRange(2, col, ultima - 1, 1).getDisplayValues();
  let fim = -1;
  for (let i = dias.length - 1; i >= -1; i--) {
    const igual = i >= 0 && dias[i][0] === dia;
    if (igual && fim < 0) fim = i;
    if (!igual && fim >= 0) { aba.deleteRows(i + 3, fim - i); fim = -1; }
  }
}

// ---- Bem-te-vi, Sabiá Lite, Sabiá: o arquivo do dia

function gravarDia(tipo, nome, dia, texto) {
  dia = String(dia || "");
  if (!/^\d{4}-\d{2}-\d{2}$/.test(dia)) return { ok: false, erro: "dia invalido" };
  const linhas = texto.split(/\r?\n/).filter(function (l) { return l.length > 0; }).map(function (l) { return linhaDia(dia, l); });
  const prefixo = TIPOS[tipo].pasta + (nome ? " " + nome : "");
  const aba = abaCom(planilha(pastaDoTipo(tipo, true), prefixo + " " + anoSemana(dia)), CAB_DIA, "A:C");
  apagarDia(aba, dia, 1);
  if (linhas.length) aba.getRange(aba.getLastRow() + 1, 1, linhas.length, CAB_DIA.length).setValues(linhas);
  return { ok: true, linhas: linhas.length };
}

// "C;13:10;0.4" -> [dia, "chuva", "13:10", 0.4, "", ...]
function linhaDia(dia, linha) {
  const c = linha.split(";");
  const letra = c[0];
  let valores = c.slice(2);
  if (letra === "E") valores = [valores.join(";")];  // o texto do evento pode ter ponto e vírgula
  const celulas = [dia, LETRAS[letra] || letra, c[1] || ""];
  for (let i = 0; i < CAB_DIA.length - 3; i++) {
    const v = valores[i];
    if (v === undefined || v === "") celulas.push("");
    else if (letra !== "E" && !isNaN(Number(v))) celulas.push(Number(v));
    else celulas.push("'" + v);  // texto puro: a planilha não lê como fórmula
  }
  return celulas;
}

// ---- João-de-Barro: as leituras que ainda não foram

function gravarPontos(ponto, texto, p) {
  ponto = limparNome(ponto) || "Ponto";
  const porMes = {};
  texto.split(/\r?\n/).forEach(function (l) {
    const c = l.split(";");
    if (c.length < 5 || !/^\d{4}-\d{2}-\d{2}$/.test(c[0]) || !/^\d{2}:\d{2}$/.test(c[1])) return;
    (porMes[c[0].slice(0, 7)] = porMes[c[0].slice(0, 7)] || []).push(["'" + ponto, c[0], c[1], Number(c[2]), Number(c[3]), Number(c[4])]);
  });
  const pasta = pastaDoTipo("joaodebarro", true);
  let gravadas = 0;
  Object.keys(porMes).forEach(function (mes) {
    const aba = abaCom(planilha(pasta, "JOAO DE BARRO " + mes), CAB_PONTO, "A:C");
    const ja = {};
    const ultima = aba.getLastRow();
    if (ultima > 1) aba.getRange(2, 1, ultima - 1, 3).getDisplayValues().forEach(function (r) { ja[r[0] + "|" + r[1] + "|" + r[2]] = true; });
    const novas = porMes[mes].filter(function (r) {
      const k = ponto + "|" + r[1] + "|" + r[2];
      if (ja[k]) return false;
      ja[k] = true;
      return true;
    });
    if (novas.length) aba.getRange(aba.getLastRow() + 1, 1, novas.length, CAB_PONTO.length).setValues(novas);
    gravadas += novas.length;
  });
  guardarLimites(pasta, ponto, p);
  return { ok: true, linhas: gravadas };
}

// Os limites de cor do ponto (encharcado, atenção, crítico), para o painel pintar as mesmas faixas
function guardarLimites(pasta, ponto, p) {
  const v = [Number(p.enc), Number(p.ate), Number(p.cri)];
  if (v.some(function (x) { return !isFinite(x) || x < 0 || x > 100; })) return;
  const pl = planilha(pasta, "JOAO DE BARRO limites");
  const aba = pl.getSheets()[0];
  if (aba.getLastRow() === 0) aba.appendRow(["ponto", "encharcado", "atencao", "critico"]);
  const nomes = aba.getRange(1, 1, aba.getLastRow(), 1).getDisplayValues().map(function (r) { return r[0]; });
  const i = nomes.indexOf(ponto);
  aba.getRange(i >= 0 ? i + 1 : aba.getLastRow() + 1, 1, 1, 4).setValues([["'" + ponto].concat(v)]);
}

// ---- Ninho: o resumo de todos

function gravarNinho(dia, texto) {
  dia = String(dia || "");
  if (!/^\d{4}-\d{2}-\d{2}$/.test(dia)) return { ok: false, erro: "dia invalido" };
  const linhas = [];
  texto.split(/\r?\n/).forEach(function (l) {
    const c = l.split(";");
    if (c.length < 3 || !/^\d\d:\d\d$/.test(c[0])) return;
    for (let i = 2; i < c.length; i++) {
      const par = c[i].split("=");
      if (par.length !== 2) continue;
      const v = Number(par[1]);
      linhas.push([dia, c[0], "'" + c[1], "'" + par[0], isNaN(v) ? "'" + par[1] : v]);
    }
  });
  const aba = abaCom(planilha(pastaDoTipo("ninho", true), "NINHO " + dia.slice(0, 7)), CAB_NINHO, "A:B");
  apagarDia(aba, dia, 1);
  if (linhas.length) aba.getRange(aba.getLastRow() + 1, 1, linhas.length, CAB_NINHO.length).setValues(linhas);
  return { ok: true, linhas: linhas.length };
}

// ---- E-mail de alerta

// Rode uma vez pelo editor (botão "Executar"): pede as autorizações, cria a
// conferência de hora em hora e manda um e-mail de teste.
function instalarAlertas() {
  ScriptApp.getProjectTriggers().forEach(function (g) {
    if (g.getHandlerFunction() === "vigiar") ScriptApp.deleteTrigger(g);
  });
  ScriptApp.newTrigger("vigiar").timeBased().everyHours(1).create();
  mandarEmail("SITIO: alertas instalados",
    "Este é o e-mail que vai receber os avisos dos módulos do sítio.\n" +
    "Falta implantar a nova versão do script e ligar o \"E-mail de alerta\" na página do módulo.");
}

// O que se sabe de cada módulo que ligou o alerta: {quem, monitorar, contato, avisado, ...}
function chaveAlerta(tipo, nome) { return "alerta|" + tipo + "|" + nome; }
function quem(tipo, nome) { return NOMES[tipo] + (nome ? " " + nome : ""); }
function lerEstado(chave) { return JSON.parse(PropertiesService.getScriptProperties().getProperty(chave) || "{}"); }
function gravarEstado(chave, estado) { PropertiesService.getScriptProperties().setProperty(chave, JSON.stringify(estado)); }

// De hora em hora: algum módulo parou de dar sinal?
function vigiar() {
  const trava = LockService.getScriptLock();
  trava.waitLock(20000);
  try {
    const tudo = PropertiesService.getScriptProperties().getProperties();
    Object.keys(tudo).forEach(function (chave) {
      if (chave.indexOf("alerta|") !== 0) return;
      const e = JSON.parse(tudo[chave]);
      if (!e.monitorar || e.avisado || !e.contato || Date.now() - e.contato < HORAS_SEM_SINAL * 3600000) return;
      mandarEmail(e.quem + " sem dar sinal",
        "O " + e.quem + " não fala com o Google desde " + dataHora(e.contato) + ".\n" +
        "Pode ser falta de energia, internet fora ou o próprio aparelho.");
      e.avisado = true;  // só depois de o e-mail sair: se falhar, tenta na próxima hora
      gravarEstado(chave, e);
    });
  } finally {
    trava.releaseLock();
  }
}

// Qualquer contato de um módulo acompanhado conta. Se ele tinha sumido, avisa que voltou.
function registrarContato(tipo, nome) {
  const chave = chaveAlerta(tipo, nome);
  const e = lerEstado(chave);
  if (!e.monitorar) return;
  e.contato = Date.now();
  if (e.avisado) {
    try {
      mandarEmail(e.quem + " voltou a dar sinal",
        "O " + e.quem + " voltou a falar com o Google em " + dataHora(e.contato) + ".\n" +
        "Confira na página se alguma coisa ficou para trás.");
      e.avisado = false;
    } catch (erro) {
      console.error(erro);  // o envio do registro não pode falhar por causa do e-mail
    }
  }
  gravarEstado(chave, e);
}

function receberSinal(tipo, nome, monitorar) {
  const chave = chaveAlerta(tipo, nome);
  const e = lerEstado(chave);
  e.quem = quem(tipo, nome);
  e.monitorar = monitorar;
  if (!monitorar) e.avisado = false;
  gravarEstado(chave, e);
  registrarContato(tipo, nome);
  return { ok: true };
}

function receberAlerta(tipo, nome, texto) {
  registrarContato(tipo, nome);
  const corpo = String(texto).trim().slice(0, 1000);
  if (!corpo) return { ok: false, erro: "alerta vazio" };
  const chave = chaveAlerta(tipo, nome);
  const e = lerEstado(chave);
  const agora = Date.now();
  // O mesmo aviso de novo em menos de 1 h (o módulo não ouviu a resposta): não repete.
  if (e.texto === corpo && agora - e.hora < 3600000) return { ok: true, repetido: true };
  const hoje = Utilities.formatDate(new Date(agora), FUSO, "yyyy-MM-dd");
  const enviados = e.dia === hoje ? e.enviados : 0;
  if (enviados >= MAX_ALERTAS_POR_DIA) return { ok: true, limite: true };
  e.quem = quem(tipo, nome);
  mandarEmail("Aviso do " + e.quem, corpo + "\n\nDetalhes na página do módulo, em Histórico.");
  e.texto = corpo;
  e.hora = agora;
  e.dia = hoje;
  e.enviados = enviados + 1;
  gravarEstado(chave, e);
  return { ok: true };
}

function mandarEmail(assunto, corpo) {
  MailApp.sendEmail(EMAIL_DESTINO || Session.getEffectiveUser().getEmail(), assunto, corpo);
}

function dataHora(ms) {
  return Utilities.formatDate(new Date(ms), FUSO, "dd/MM 'às' HH:mm");
}

// ---- Quem já mandou (o painel usa para saber o que mostrar)

function anotarModulo(tipo, nome) {
  const props = PropertiesService.getScriptProperties();
  const lista = JSON.parse(props.getProperty("modulos") || "{}");
  const k = tipo + "|" + nome;
  lista[k] = { tipo: tipo, nome: nome, ultimo: new Date().toISOString() };
  props.setProperty("modulos", JSON.stringify(lista));
}

function modulosConhecidos() {
  const lista = JSON.parse(PropertiesService.getScriptProperties().getProperty("modulos") || "{}");
  return Object.keys(lista).map(function (k) { return lista[k]; });
}

// ---- Conferência: linhas por dia em cada pasta, ao lado do que o Ninho registrou

function textoDia(d) {
  return Utilities.formatDate(d, Session.getScriptTimeZone(), "yyyy-MM-dd");
}

function contarPorDia(tipo, desde) {
  const pasta = pastaDoTipo(tipo, false);
  if (!pasta) return null;
  const contagem = {};
  const arquivos = pasta.getFilesByType(MimeType.GOOGLE_SHEETS);
  while (arquivos.hasNext()) {
    const arq = arquivos.next();
    if (arq.getLastUpdated() < new Date(desde + "T00:00:00")) continue;  // planilha velha: nem abre
    const aba = SpreadsheetApp.open(arq).getSheets()[0];
    const ultima = aba.getLastRow();
    if (ultima < 2) continue;
    const col = aba.getRange(1, 1, 1, aba.getLastColumn()).getDisplayValues()[0].indexOf("dia");
    if (col < 0) continue;
    aba.getRange(2, col + 1, ultima - 1, 1).getDisplayValues().forEach(function (l) {
      const d = String(l[0]).slice(0, 10);
      if (d >= desde) contagem[d] = (contagem[d] || 0) + 1;
    });
  }
  return contagem;
}

function conferir() {
  const hoje = new Date();
  const dias = [];
  for (let i = DIAS_CONFERIDOS - 1; i >= 0; i--) dias.push(textoDia(new Date(hoje.getTime() - i * 86400000)));
  const desde = dias[0];
  const pastas = {};
  ["joaodebarro", "bemtevi", "sabia", "sabialite"].forEach(function (t) { pastas[TIPOS[t].pasta] = contarPorDia(t, desde); });
  // Módulos que o Ninho registrou em cada dia
  const ninho = {};
  const pn = pastaDoTipo("ninho", false);
  if (pn) {
    const arquivos = pn.getFilesByType(MimeType.GOOGLE_SHEETS);
    while (arquivos.hasNext()) {
      const arq = arquivos.next();
      if (arq.getLastUpdated() < new Date(desde + "T00:00:00")) continue;
      const aba = SpreadsheetApp.open(arq).getSheets()[0];
      const ultima = aba.getLastRow();
      if (ultima < 2) continue;
      aba.getRange(2, 1, ultima - 1, 3).getDisplayValues().forEach(function (l) {
        if (l[0] < desde) return;
        ninho[l[0]] = ninho[l[0]] || {};
        ninho[l[0]][l[2]] = (ninho[l[0]][l[2]] || 0) + 1;
      });
    }
  }
  return { ok: true, dias: dias, pastas: pastas, ninho: ninho, quando: new Date().toISOString() };
}
