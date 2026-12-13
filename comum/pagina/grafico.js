/* =====================================================================
   GRÁFICO COMUM: Dia, Semana ou Mês, com ‹ › para andar entre os períodos,
   faixas coloridas atrás da linha e o valor ao passar o dedo.
   Veio do gráfico de umidade do João-de-Barro; serve para umidade, temperatura,
   chuva etc.

   Um gráfico só (Solo):
     const g = criarGrafico("meuGrafico", {
       titulo: "Umidade", unidade: "%", min: 0, max: 100, marcasY: [0, 25, 50, 75, 100],
       faixas: () => [{de: 85, ate: 100, cor: "#2B6CA3"}, ...],
       buscar: async (t0, t1) => [[tempo, valor], ...],
       diasGuardados: 75
     });

   Vários gráficos com um seletor de período só (Clima, como no Sabiá):
     const g = criarGraficos("meusGraficos", [
       {titulo: "Chuva", unidade: "mm", tipo: "barras", casas: 1,
        series: [{cor: "#2B6CA3", juntar: "soma", buscar: async (t0, t1) => [...]}]},
       {titulo: "Vento", unidade: "km/h", series: [{nome: "Vento", cor: ..., buscar}, {nome: "Rajada", juntar: "max", ...}]},
     ], {diasGuardados: 75});
   Cada gráfico: titulo, unidade, casas, tipo ("linha", "barras" ou "pontos": um
   ponto por leitura, sem juntar), min/max/marcasY (sem eles a escala se ajusta aos
   dados), folga (margem da escala automática), faixas(), vazio (texto quando não há
   dado), limites() ([{valor, cor, nome, acima}]: linha colorida com o nome no canto,
   como no João-de-Barro), rotuloY(v) (texto das marcas do eixo), quando() (false: o cartão some) e
   longo: {...} (o que muda na Semana e no Mês, ex.: pontos no Dia e barras no resto).
   Cada série: nome, cor, buscar(t0, t1), juntar ("media", "max", "min" ou "soma")
   para os pontos de um mesmo bloco, e oculta (não desenha; só aparece na dica).
   Linhas usam blocos de 30 min (dia), 2 h (semana) e 6 h (mês); barras, 1 h no dia
   e 1 dia na semana e no mês.

     g.desenhar();   // ao abrir a guia
     g.limpar();     // esquece o que foi baixado (depois de uma leitura nova)
   O HTML é só <div id="meuGrafico"></div>: o resto é criado aqui.
   ===================================================================== */
function meiaNoite(t) { const d = new Date(t * 1000); d.setHours(0, 0, 0, 0); return d.getTime() / 1000; }
const dataCurta = t => { const d = new Date(t * 1000); return d.getDate() + "/" + (d.getMonth() + 1); };
const diaSemana = t => new Date(t * 1000).toLocaleDateString("pt-BR", {weekday: "short"}).replace(".", "");

function criarGrafico(id, op) {
  const def = Object.assign({}, op, {series: [{cor: "#1B2A22", juntar: "media", buscar: op.buscar}]});
  return criarGraficos(id, [def], {diasGuardados: op.diasGuardados, sozinho: true});
}

// Escala automática: marcas "redondas" (1, 2, 2,5 ou 5 x 10^n) cobrindo os dados.
function escalaAuto(lo, hi, zero) {
  if (zero) lo = Math.min(0, lo);
  if (!(hi > lo)) { hi = lo + 1; lo = zero ? lo : lo - 1; }
  const bruto = (hi - lo) / 4, pot = Math.pow(10, Math.floor(Math.log10(bruto)));
  const passo = [1, 2, 2.5, 5, 10].map(m => m * pot).find(p => p >= bruto);
  const min = Math.floor(lo / passo) * passo, max = Math.ceil(hi / passo) * passo, marcas = [];
  for (let v = min; v <= max + passo / 2; v += passo) marcas.push(Math.round(v * 1000) / 1000);
  return {min, max, marcas};
}
const rotuloEixo = v => Math.abs(v) >= 10000 ? num(v / 1000) + " mil" : Number(v.toFixed(2)).toLocaleString("pt-BR", {maximumFractionDigits: 2});

function criarGraficos(id, defs, op = {}) {
  const raiz = $(id);
  const g = {periodo: "dia", desloc: 0, cache: new Map()};
  const cartao = (d, i) => `
    <div class="cartao grafico" data-g="${i}">
      <div class="linha" style="margin-bottom:8px"><h3 class="titulo-secao" data-titulo></h3><span class="suave pequeno" data-resumo></span></div>
      <div data-svg></div>
      <p class="dica suave pequeno">&nbsp;</p>
      <div class="legenda" data-legenda></div>
    </div>`;
  // No Dia vale o gráfico como foi pedido; na Semana e no Mês entra o que estiver em "longo".
  const defDe = c => g.periodo !== "dia" && c.def.longo ? Object.assign({}, c.def, c.def.longo) : c.def;
  raiz.innerHTML = `
    <div class="controles" style="margin-bottom:12px">
      <div class="periodos"><button type="button" data-p="dia" class="ativo">Dia</button><button type="button" data-p="semana">Semana</button><button type="button" data-p="mes">Mês</button></div>
      <div class="navegar"><button type="button" data-antes aria-label="Período anterior">‹</button><span data-rotulo>Hoje</span><button type="button" data-depois aria-label="Próximo período">›</button></div>
    </div>
    <div class="${op.sozinho ? "" : "graficos"}">${defs.map(cartao).join("")}</div>`;
  const q = s => raiz.querySelector(s);
  const cartoes = defs.map((d, i) => ({def: d, el: raiz.querySelector(`[data-g="${i}"]`), atual: null}));

  function periodo() {
    const agora = app.estado ? app.estado.agora : Math.floor(Date.now() / 1000);
    const hoje = meiaNoite(agora), k = g.desloc;
    if (g.periodo === "dia") {
      const t0 = meiaNoite(hoje + k * DIA + 3600), t1 = meiaNoite(t0 + DIA + 3600);
      return {t0, t1, bloco: 1800, agora, rotulo: k === 0 ? "Hoje" : k === -1 ? "Ontem" : diaSemana(t0) + ", " + dataCurta(t0)};
    }
    if (g.periodo === "semana") {
      const t1 = meiaNoite(hoje + (k * 7 + 1) * DIA + 3600), t0 = meiaNoite(t1 - 7 * DIA + 3600);
      return {t0, t1, bloco: 7200, agora, rotulo: k === 0 ? "Últimos 7 dias" : dataCurta(t0) + " a " + dataCurta(t1 - DIA)};
    }
    const d = new Date(agora * 1000); d.setHours(0, 0, 0, 0); d.setDate(1); d.setMonth(d.getMonth() + k);
    const t0 = d.getTime() / 1000; d.setMonth(d.getMonth() + 1);
    const r = new Date(t0 * 1000).toLocaleDateString("pt-BR", {month: "long", year: "numeric"});
    return {t0, t1: d.getTime() / 1000, bloco: 21600, agora, rotulo: r[0].toUpperCase() + r.slice(1)};
  }

  async function pontos(serie, t0, t1, agora) {
    let mapa = g.cache.get(serie);
    if (!mapa) g.cache.set(serie, mapa = new Map());
    const chave = t0 + "-" + t1, c = mapa.get(chave);
    if (c && (t1 < agora - 3600 || Date.now() - c.em < 60000)) return c.pontos;
    const p = await serie.buscar(t0, Math.min(t1, agora + 60));
    mapa.set(chave, {pontos: p || [], em: Date.now()});
    return p || [];
  }

  // Junta os pontos em blocos: {k, t (meio do bloco), v}
  function juntar(lista, per, barras, modo) {
    const dia = g.periodo === "dia";
    const blocos = new Map();
    for (const [t, v] of lista) {
      if (t < per.t0 || t >= per.t1 || v == null || isNaN(v)) continue;
      let k, ini, fim;
      if (barras && !dia) { ini = meiaNoite(t); fim = meiaNoite(ini + DIA + 3600); k = ini; }
      else { const tam = barras ? 3600 : per.bloco; k = Math.floor((t - per.t0) / tam); ini = per.t0 + k * tam; fim = ini + tam; }
      const b = blocos.get(k) || {ini, fim, s: 0, n: 0, max: -Infinity, min: Infinity};
      b.s += v; b.n++; b.max = Math.max(b.max, v); b.min = Math.min(b.min, v);
      blocos.set(k, b);
    }
    return [...blocos.entries()].sort((a, b) => a[0] - b[0]).map(([k, b]) => ({
      k, ini: b.ini, fim: b.fim, t: (b.ini + b.fim) / 2,
      v: modo === "soma" ? b.s : modo === "max" ? b.max : modo === "min" ? b.min : b.s / b.n
    }));
  }

  function desenharCartao(c, d, per, dados) {
    const casas = d.casas == null ? 0 : d.casas, barras = d.tipo === "barras", pontosSoltos = d.tipo === "pontos";
    const q = s => c.el.querySelector(s);
    q("[data-titulo]").innerHTML = `${texto(d.titulo)} <small class="suave" style="font-weight:400">${texto(d.unidade)}</small>`;
    const visiveis = d.legenda || d.series.filter(s => !s.oculta);
    q("[data-legenda]").innerHTML = d.legenda || visiveis.length > 1 ? visiveis.map(l => `<span><i style="background:${l.cor}"></i>${texto(l.nome)}</span>`).join("") : "";
    const series = d.series.map((s, i) => ({cor: s.cor || "#1B2A22", nome: s.nome || "", oculta: !!s.oculta,
      pts: pontosSoltos ? dados[i].filter(([t]) => t >= per.t0 && t < per.t1).map(([t, v], k) => ({k, t, ini: t, fim: t, v}))
                        : juntar(dados[i], per, barras, s.juntar || (barras ? "soma" : "media"))}));
    const todos = series.filter(s => !s.oculta).flatMap(s => s.pts.map(p => p.v));
    let {min, max, marcasY} = d;
    if (min == null || max == null) {
      const folga = d.folga || 0;
      const e = escalaAuto(todos.length ? Math.min(...todos) - folga : 0, todos.length ? Math.max(...todos) + folga : 1, barras || d.zero);
      ({min, max} = e); marcasY = e.marcas;
    }

    const alvo = q("[data-svg]");
    const W = Math.max(300, Math.round(alvo.clientWidth || 520)), H = W >= 700 ? 300 : 210, E = 44, D = 8, T = 8, B = 24;
    const largura = W - E - D, altura = H - T - B;
    const X = t => E + (t - per.t0) / (per.t1 - per.t0) * largura;
    const Y = v => T + (max - Math.max(min, Math.min(max, v))) / (max - min) * altura;

    let s = `<svg viewBox="0 0 ${W} ${H}" role="img" aria-label="${texto(d.titulo)}: ${per.rotulo}">`;
    for (const f of (d.faixas ? d.faixas() : []))
      s += `<rect x="${E}" y="${Y(f.ate)}" width="${largura}" height="${Math.max(0, Y(f.de) - Y(f.ate))}" fill="${f.cor}" opacity=".12"/>`;
    for (const v of marcasY) {
      s += `<line x1="${E}" x2="${W - D}" y1="${Y(v)}" y2="${Y(v)}" stroke="#E6E2D6"/>`;
      s += `<text x="${E - 6}" y="${Y(v) + 4}" text-anchor="end" font-size="11" fill="#55635B">${texto(d.rotuloY ? d.rotuloY(v) : rotuloEixo(v))}</text>`;
    }
    const marca = (t, rot, forte) => {
      const x = X(t);
      s += `<line x1="${x}" x2="${x}" y1="${T}" y2="${H - B}" stroke="${forte ? "#DDD8C9" : "#EFECE3"}"/>`;
      if (rot) s += `<text x="${x + 3}" y="${H - 8}" font-size="11" fill="#55635B">${rot}</text>`;
    };
    if (g.periodo === "dia") {
      const passo = largura / 24 >= 34 ? 1 : largura / 24 >= 17 ? 2 : largura / 24 >= 11 ? 3 : 6;
      for (let h = 0; h < 24; h += passo) marca(per.t0 + h * 3600, h + "h", h % 6 === 0);
    } else if (g.periodo === "semana") {
      for (let d7 = 0; d7 < 7; d7++) { const t = meiaNoite(per.t0 + d7 * DIA + 3600); marca(t, largura / 7 >= 80 ? diaSemana(t) + " " + dataCurta(t) : diaSemana(t), true); }
    } else {
      const n = Math.round((per.t1 - per.t0) / DIA), pulo = largura / n >= 30 ? 1 : largura / n >= 16 ? 2 : 5;
      for (let i = 0; i < n; i++) {
        const t = meiaNoite(per.t0 + i * DIA + 3600), dia = new Date(t * 1000).getDate();
        marca(t, (dia - 1) % pulo === 0 && dia <= n - (pulo > 1 ? 1 : 0) ? String(dia) : "", (dia - 1) % pulo === 0);
      }
    }
    if (per.agora > per.t0 && per.agora < per.t1) s += `<line x1="${X(per.agora)}" x2="${X(per.agora)}" y1="${T}" y2="${H - B}" stroke="#8A948E"/>`;
    // Limites como no João-de-Barro (e na Raks): linha da cor da faixa e o nome no canto direito.
    for (const l of (d.limites ? d.limites() : [])) {
      s += `<line x1="${E}" x2="${W - D}" y1="${Y(l.valor)}" y2="${Y(l.valor)}" stroke="${l.cor}" stroke-width="1.6"/>`;
      s += `<text x="${W - D - 6}" y="${Y(l.valor) + (l.acima ? -5 : 13)}" text-anchor="end" font-size="11" font-weight="600" fill="${l.cor}">${texto(l.nome)}</text>`;
    }

    if (todos.length) {
      series.forEach((se, i) => {
        if (se.oculta) return;
        if (pontosSoltos) {
          for (const p of se.pts) s += `<circle cx="${X(p.t).toFixed(1)}" cy="${Y(p.v).toFixed(1)}" r="4.5" fill="${se.cor}" fill-opacity=".55" stroke="${se.cor}" stroke-width="1"/>`;
          return;
        }
        if (barras) {
          const n = series.filter(x => !x.oculta).length;
          for (const p of se.pts) {
            const x0 = X(p.ini), w = (X(p.fim) - x0) * 0.72, x = x0 + (X(p.fim) - x0) * 0.14 + w / n * i;
            s += `<rect x="${x.toFixed(1)}" y="${Y(Math.max(p.v, min)).toFixed(1)}" width="${Math.max(1, w / n - 1).toFixed(1)}" height="${Math.max(0, Y(min) - Y(p.v)).toFixed(1)}" rx="1.5" fill="${se.cor}"/>`;
          }
          return;
        }
        let caminho = "", ant = null;
        for (const p of se.pts) { caminho += (ant === null || p.k - ant > 2 ? "M" : "L") + X(p.t).toFixed(1) + " " + Y(p.v).toFixed(1); ant = p.k; }
        s += `<path d="${caminho}" fill="none" stroke="${se.cor}" stroke-width="2.2" stroke-linejoin="round" stroke-linecap="round"/>`;
        if (se.pts.length === 1) s += `<circle cx="${X(se.pts[0].t)}" cy="${Y(se.pts[0].v)}" r="3" fill="${se.cor}"/>`;
      });
      const vs = series[0].pts.map(p => p.v), un = " " + d.unidade;
      let resumo = "";
      if (d.resumo) resumo = d.resumo(series.map(x => x.pts.map(p => p.v)), g.periodo);
      else if (barras && (d.series[0].juntar || "soma") === "soma") resumo = "total " + num(vs.reduce((a, b) => a + b, 0), casas) + un;
      else if (series.length === 1) resumo = "mín " + num(Math.min(...vs), casas) + " · média " + num(vs.reduce((a, b) => a + b, 0) / vs.length, casas) + " · máx " + num(Math.max(...vs), casas) + un;
      q("[data-resumo]").textContent = resumo;
    } else {
      s += `<text x="${E + largura / 2}" y="${T + altura / 2}" text-anchor="middle" font-size="13" fill="#55635B">${texto(d.vazio || "Sem leituras neste período")}</text>`;
      q("[data-resumo]").textContent = "";
    }
    s += `<line class="guia" y1="${T}" y2="${H - B}" stroke="#8A948E" stroke-dasharray="3 3" visibility="hidden"/>`;
    if (!barras) series.forEach((se, i) => { if (!se.oculta) s += `<circle class="marca-ponto" data-i="${i}" r="${pontosSoltos ? 6 : 4}" fill="${pontosSoltos ? "none" : "#fff"}" stroke="${se.cor}" stroke-width="2" visibility="hidden"/>`; });
    s += `</svg>`;
    alvo.innerHTML = s;
    q(".dica").innerHTML = "&nbsp;";
    c.atual = {series, X, Y, W, casas, barras, pontosSoltos, def: d, dia: g.periodo === "dia"};
  }

  g.desenhar = async function () {
    const per = periodo();
    raiz.querySelectorAll(".periodos button").forEach(b => b.classList.toggle("ativo", b.dataset.p === g.periodo));
    q("[data-rotulo]").textContent = per.rotulo;
    q("[data-depois]").disabled = g.desloc >= 0;
    q("[data-antes]").disabled = per.t0 < per.agora - (op.diasGuardados || 75) * DIA;
    await Promise.all(cartoes.map(async c => {
      const mostrar = !c.def.quando || c.def.quando();
      c.el.classList.toggle("oculto", !mostrar);
      if (!mostrar) return;
      const d = defDe(c);
      const dados = await Promise.all(d.series.map(se => pontos(se, per.t0, per.t1, per.agora).catch(() => [])));
      const agora = periodo();
      if (agora.t0 !== per.t0 || agora.t1 !== per.t1) return;  // a pessoa já mudou de período
      desenharCartao(c, d, per, dados);
    }));
  };

  function mostrarPonto(c, ev) {
    const svg = c.el.querySelector("svg"), a = c.atual;
    if (!svg || !a) return;
    const r = svg.getBoundingClientRect(), px = (ev.clientX - r.left) * a.W / r.width;
    if (a.pontosSoltos) return mostrarPontoSolto(c, svg, a, px, (ev.clientY - r.top) * a.W / r.width);
    const tempos = [...new Set(a.series.flatMap(se => se.pts.map(p => p.t)))];
    if (!tempos.length) return;
    let t = tempos[0];
    for (const x of tempos) if (Math.abs(a.X(x) - px) < Math.abs(a.X(t) - px)) t = x;
    const x = a.X(t), guia = svg.querySelector(".guia");
    guia.setAttribute("x1", x); guia.setAttribute("x2", x); guia.setAttribute("visibility", "visible");
    const partes = [];
    let ref = null;
    a.series.forEach((se, i) => {
      const p = se.pts.find(p => p.t === t), m = svg.querySelector(`.marca-ponto[data-i="${i}"]`);
      if (m) { m.setAttribute("visibility", p ? "visible" : "hidden"); if (p) { m.setAttribute("cx", x); m.setAttribute("cy", a.Y(p.v)); } }
      if (p) {
        ref = ref || p;
        const valor = a.def.textoValor ? a.def.textoValor(p.v, i) : num(p.v, a.casas + (a.barras || a.series.length > 1 ? 0 : 1)) + " " + (se.unidade || a.def.unidade);
        partes.push((se.nome ? se.nome + " " : "") + valor);
      }
    });
    const hora = d => d.toLocaleTimeString("pt-BR", {hour: "2-digit", minute: "2-digit"});
    const ini = new Date(ref.ini * 1000), diaTodo = ref.fim - ref.ini >= DIA - 3600;
    const data = ini.toLocaleDateString("pt-BR", {weekday: "short", day: "2-digit", month: "2-digit"}).replace(".", "");
    const quando = diaTodo ? data : a.dia ? hora(ini) + (a.barras ? "–" + hora(new Date(ref.fim * 1000)) : "") : data + " " + hora(ini);
    c.el.querySelector(".dica").textContent = quando + ": " + partes.join(" · ");
  }
  // Pontos soltos (um raio, por exemplo): o mais perto do dedo, nas duas direções.
  function mostrarPontoSolto(c, svg, a, px, py) {
    let melhor = null, dist = Infinity, cor = "";
    for (const se of a.series) for (const p of se.pts) {
      const dx = a.X(p.t) - px, dy = a.Y(p.v) - py, d2 = dx * dx + dy * dy;
      if (d2 < dist) { dist = d2; melhor = p; cor = se.cor; }
    }
    if (!melhor) return;
    const x = a.X(melhor.t), guia = svg.querySelector(".guia"), m = svg.querySelector(".marca-ponto");
    guia.setAttribute("x1", x); guia.setAttribute("x2", x); guia.setAttribute("visibility", "visible");
    if (m) { m.setAttribute("cx", x); m.setAttribute("cy", a.Y(melhor.v)); m.setAttribute("stroke", cor); m.setAttribute("visibility", "visible"); }
    const hora = new Date(melhor.t * 1000).toLocaleTimeString("pt-BR", {hour: "2-digit", minute: "2-digit"});
    c.el.querySelector(".dica").textContent = hora + ": " + (a.def.textoValor ? a.def.textoValor(melhor.v, 0) : num(melhor.v, a.casas) + " " + a.def.unidade);
  }
  for (const c of cartoes) {
    c.el.querySelector("[data-svg]").addEventListener("pointermove", ev => mostrarPonto(c, ev));
    c.el.querySelector("[data-svg]").addEventListener("pointerdown", ev => mostrarPonto(c, ev));
  }
  q(".periodos").onclick = ev => { const b = ev.target.closest("button"); if (!b) return; g.periodo = b.dataset.p; g.desloc = 0; g.desenhar(); };
  q("[data-antes]").onclick = () => { g.desloc--; g.desenhar(); };
  q("[data-depois]").onclick = () => { if (g.desloc < 0) g.desloc++; g.desenhar(); };
  let espera = 0;
  window.addEventListener("resize", () => { clearTimeout(espera); espera = setTimeout(() => !raiz.closest(".oculto") && g.desenhar(), 150); });
  g.limpar = () => g.cache.clear();
  return g;
}
