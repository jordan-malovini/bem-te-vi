/**
 * SÍTIO Painel - os gráficos de TODOS os módulos, lidos das planilhas que o Sitio.gs grava.
 *
 * Projeto do Apps Script SEPARADO do que recebe (o que recebe fica em "Qualquer pessoa";
 * este fica em "Somente eu", porque mostra os dados). Dois arquivos: Painel.gs (este) e
 * Painel.html (gerado por tools/gerar_painel_sitio.py no Ninho, com o mesmo gráfico das páginas).
 *
 * Mostra só o que existe no Drive: com Bem-te-vi, o clima; com João-de-Barro, o solo;
 * com Sabiá Lite (ou Sabiá), as regas por setor; com o Ninho, o resumo dele.
 * Só lê as planilhas: não muda nada nelas.
 */

const RAIZ = "SITIO";
const PASTAS = { bemtevi: "BEM-TE-VI", sabialite: "SABIA-LITE", sabia: "SABIA", joaodebarro: "JOAO DE BARRO", ninho: "NINHO" };
const NOMES_TIPO = { bemtevi: "Bem-te-vi", sabialite: "Sabiá Lite", sabia: "Sabiá", joaodebarro: "João-de-Barro", ninho: "Ninho" };
const SERIES_CLIMA = [["temp_max", "Temperatura máxima", "°C"], ["temp_min", "Temperatura mínima", "°C"], ["umidade", "Umidade do ar", "%"],
  ["pressao", "Pressão", "hPa"], ["luz", "Luz", "lux"], ["vento", "Vento", "m/s"], ["rajada", "Rajada", "m/s"]];
const PONTOS_POR_SERIE = 800;

function doGet() {
  return HtmlService.createHtmlOutputFromFile("Painel")
    .setTitle("Sítio")
    .addMetaTag("viewport", "width=device-width, initial-scale=1");
}

function pastaDoTipo(tipo) {
  const nome = PASTAS[tipo];
  const raiz = DriveApp.getFoldersByName(RAIZ);
  if (raiz.hasNext()) {
    const dentro = raiz.next().getFoldersByName(nome);
    if (dentro.hasNext()) return dentro.next();
  }
  const soltas = DriveApp.getFoldersByName(nome);  // dos scripts antigos, um por módulo
  return soltas.hasNext() ? soltas.next() : null;
}

// As planilhas de dados de um tipo mexidas desde `desde` (segundos)
function planilhas(tipo, desde) {
  const pasta = pastaDoTipo(tipo);
  if (!pasta) return [];
  const lista = [];
  const arquivos = pasta.getFilesByType(MimeType.GOOGLE_SHEETS);
  while (arquivos.hasNext()) {
    const a = arquivos.next();
    if (/limites$/.test(a.getName())) continue;
    if (desde && a.getLastUpdated().getTime() / 1000 < desde) continue;
    lista.push(a);
  }
  return lista;
}

// "BEM-TE-VI Estação 2026-S50" -> "Estação"; sem nome (scripts antigos) -> o nome do tipo
function nomeDaPlanilha(tipo, nomeArquivo) {
  const meio = nomeArquivo.slice(PASTAS[tipo].length).replace(/\s\d{4}-(S\d{2}|\d{2})$/, "").trim();
  return meio || NOMES_TIPO[tipo];
}

function instante(dia, hora) {
  const p = String(dia).split("-").map(Number), h = String(hora).split(":").map(Number);
  if (p.length !== 3 || h.length !== 2 || p.some(isNaN) || h.some(isNaN)) return null;
  return new Date(p[0], p[1] - 1, p[2], h[0], h[1]).getTime() / 1000;
}
const numero = function (v) { return v === "" || v === null || v === undefined || isNaN(Number(v)) ? null : Number(v); };

// Lê tudo de `desde` a `ate` e entrega: series {chave: [[t, v]]}, info {chave: {modulo, rotulo, unidade, tipo}},
// regas [[t, modulo, setor, minutos]], ultimos {modulo: {tipo, t, valores}}
function ler(desde, ate) {
  const series = {}, info = {}, regas = [], ultimos = {};
  const por = function (tipo, modulo, serie, rotulo, unidade, t, v) {
    if (v === null || t === null || t < desde || t > ate) return;
    const k = tipo + "|" + modulo + "|" + serie;
    if (!info[k]) info[k] = { chave: k, tipo: tipo, modulo: modulo, rotulo: rotulo, unidade: unidade };
    (series[k] = series[k] || []).push([t, v]);
  };
  const ultimo = function (modulo, tipo, t, valores) {
    if (t === null) return;
    const u = ultimos[modulo];
    if (!u || u.t <= t) ultimos[modulo] = { tipo: tipo, t: t, valores: Object.assign(u && u.t === t ? u.valores : {}, valores) };
  };

  ["bemtevi", "sabialite", "sabia"].forEach(function (tipo) {
    planilhas(tipo, desde - 8 * 86400).forEach(function (arq) {
      const modulo = nomeDaPlanilha(tipo, arq.getName());
      const chuvaDia = {};
      const linhas = SpreadsheetApp.open(arq).getSheets()[0].getDataRange().getValues();
      linhas.sort(function (a, b) { return String(a[0] + a[2]) < String(b[0] + b[2]) ? -1 : 1; });
      linhas.forEach(function (l) {
        const dia = String(l[0]), oque = l[1], t = instante(dia, l[2]);
        if (!/^\d{4}-\d{2}-\d{2}$/.test(dia) || t === null) return;
        if (oque === "clima") {
          const vals = {};
          SERIES_CLIMA.forEach(function (s, i) { const v = numero(l[3 + i]); por(tipo, modulo, s[0], s[1], s[2], t, v); if (v !== null) vals[s[0]] = v; });
          ultimo(modulo, tipo, t, vals);
          por(tipo, modulo, "chuva", "Chuva do dia", "mm", t, Math.round((chuvaDia[dia] || 0) * 10) / 10);  // a linha segue entre as chuvas
        } else if (oque === "chuva") {
          chuvaDia[dia] = (chuvaDia[dia] || 0) + (numero(l[3]) || 0);
          por(tipo, modulo, "chuva", "Chuva do dia", "mm", t, Math.round(chuvaDia[dia] * 10) / 10);
          ultimo(modulo, tipo, t, { chuva: Math.round(chuvaDia[dia] * 10) / 10 });
        } else if (oque === "raio") {
          por(tipo, modulo, "raio", "Raios (distância)", "km", t, numero(l[3]));
        } else if (oque === "rega") {
          const setor = numero(l[3]), seg = numero(l[4]);
          if (setor === null || seg === null) return;
          por(tipo, modulo, "setor" + setor, "Setor " + setor + " (min regados)", "min", t, Math.round(seg / 6) / 10);
          if (t >= desde && t <= ate) regas.push([t, modulo, setor, Math.round(seg / 6) / 10]);
          ultimo(modulo, tipo, t, { rega: "Setor " + setor });
        }
      });
    });
  });

  planilhas("joaodebarro", desde - 35 * 86400).forEach(function (arq) {
    SpreadsheetApp.open(arq).getSheets()[0].getDataRange().getValues().forEach(function (l) {
      const ponto = String(l[0]).replace(/^'/, ""), t = instante(l[1], l[2]);
      if (!ponto || ponto === "ponto" || t === null) return;
      const u = numero(l[3]), b = numero(l[5]);
      por("joaodebarro", ponto, "umidade", "Umidade do solo", "%", t, u);
      por("joaodebarro", ponto, "bateria", "Bateria", "mV", t, b);
      ultimo(ponto, "joaodebarro", t, { umidade: u, bateria: b });
    });
  });

  planilhas("ninho", desde - 35 * 86400).forEach(function (arq) {
    SpreadsheetApp.open(arq).getSheets()[0].getDataRange().getValues().forEach(function (l) {
      const t = instante(l[0], l[1]), v = numero(l[4]);
      if (t === null || v === null) return;
      const host = String(l[2]).replace(/^'/, ""), serie = String(l[3]).replace(/^'/, "");
      por("ninho", "Ninho: " + host, serie, serie, "", t, v);
    });
  });

  Object.keys(series).forEach(function (k) {
    const s = series[k].sort(function (a, b) { return a[0] - b[0]; });
    const pulo = Math.ceil(s.length / PONTOS_POR_SERIE);
    if (pulo > 1) series[k] = s.filter(function (_, i) { return i % pulo === 0 || i === s.length - 1; });
  });
  regas.sort(function (a, b) { return b[0] - a[0]; });
  return { series: series, info: info, regas: regas, ultimos: ultimos };
}

// O que existe (últimos 35 dias), os últimos valores e as regas dos últimos 7 dias
function inicio() {
  const agora = Date.now() / 1000;
  const r = ler(agora - 35 * 86400, agora);
  return {
    series: Object.keys(r.info).map(function (k) { return r.info[k]; }),
    ultimos: r.ultimos,
    regas: r.regas.filter(function (x) { return x[0] >= agora - 7 * 86400; }).slice(0, 200)
  };
}

// As séries de um período, para o gráfico
function dados(desde, ate) {
  return ler(desde, ate).series;
}
