/* =====================================================================
   GRÁFICO COMUM: Dia, Semana ou Mês, com ‹ › para andar entre os períodos,
   faixas coloridas atrás da linha e o valor ao passar o dedo.
   Veio do gráfico de umidade do João-de-Barro; serve para umidade, temperatura,
   chuva etc. Uso:
     const g = criarGrafico("meuGrafico", {
       titulo: "Umidade", unidade: "%", min: 0, max: 100, marcasY: [0, 25, 50, 75, 100],
       faixas: () => [{de: 85, ate: 100, cor: "#2B6CA3"}, ...],
       buscar: async (t0, t1) => [[tempo, valor], ...],
       diasGuardados: 75
     });
     g.desenhar();   // ao abrir a guia
     g.limpar();     // esquece o que foi baixado (depois de uma leitura nova)
   O HTML é só <div id="meuGrafico"></div>: o resto é criado aqui.
   ===================================================================== */
function meiaNoite(t) { const d = new Date(t * 1000); d.setHours(0, 0, 0, 0); return d.getTime() / 1000; }
const dataCurta = t => { const d = new Date(t * 1000); return d.getDate() + "/" + (d.getMonth() + 1); };
const diaSemana = t => new Date(t * 1000).toLocaleDateString("pt-BR", {weekday: "short"}).replace(".", "");

function criarGrafico(id, op) {
  const raiz = $(id);
  const g = {periodo: "dia", desloc: 0, cache: new Map(), atual: null};
  raiz.innerHTML = `
    <div class="controles" style="margin-bottom:12px">
      <div class="periodos"><button type="button" data-p="dia" class="ativo">Dia</button><button type="button" data-p="semana">Semana</button><button type="button" data-p="mes">Mês</button></div>
      <div class="navegar"><button type="button" data-antes aria-label="Período anterior">‹</button><span data-rotulo>Hoje</span><button type="button" data-depois aria-label="Próximo período">›</button></div>
    </div>
    <div class="cartao grafico">
      <div class="linha" style="margin-bottom:8px"><h3 class="titulo-secao">${texto(op.titulo)} <small class="suave" style="font-weight:400">${texto(op.unidade)}</small></h3><span class="suave pequeno" data-resumo></span></div>
      <div data-svg></div>
      <p class="dica suave pequeno">&nbsp;</p>
      ${op.legenda ? `<div class="legenda">${op.legenda.map(l => `<span><i style="background:${l.cor}"></i>${texto(l.nome)}</span>`).join("")}</div>` : ""}
    </div>`;
  const q = s => raiz.querySelector(s);
  const casas = op.casas == null ? 0 : op.casas;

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

  async function pontos(t0, t1, agora) {
    const chave = t0 + "-" + t1, c = g.cache.get(chave);
    if (c && (t1 < agora - 3600 || Date.now() - c.em < 60000)) return c.pontos;
    const p = await op.buscar(t0, Math.min(t1, agora + 60));
    g.cache.set(chave, {pontos: p || [], em: Date.now()});
    return p || [];
  }

  g.desenhar = async function () {
    const per = periodo();
    raiz.querySelectorAll(".periodos button").forEach(b => b.classList.toggle("ativo", b.dataset.p === g.periodo));
    q("[data-rotulo]").textContent = per.rotulo;
    q("[data-depois]").disabled = g.desloc >= 0;
    q("[data-antes]").disabled = per.t0 < per.agora - (op.diasGuardados || 75) * DIA;
    let lista = [];
    try { lista = await pontos(per.t0, per.t1, per.agora); } catch (e) {}
    if (periodo().t0 !== per.t0) return;  // a pessoa já mudou de período

    const alvo = q("[data-svg]");
    const W = Math.max(320, Math.round(alvo.clientWidth || 520)), H = W >= 700 ? 300 : 210, E = 38, D = 8, T = 8, B = 24;
    const largura = W - E - D, altura = H - T - B, min = op.min, max = op.max;
    const X = t => E + (t - per.t0) / (per.t1 - per.t0) * largura;
    const Y = v => T + (max - Math.max(min, Math.min(max, v))) / (max - min) * altura;

    const blocos = new Map();
    for (const [t, v] of lista) {
      if (t < per.t0 || t >= per.t1) continue;
      const k = Math.floor((t - per.t0) / per.bloco), b = blocos.get(k) || {s: 0, n: 0};
      b.s += v; b.n++; blocos.set(k, b);
    }
    const serie = [...blocos.entries()].sort((a, b) => a[0] - b[0]).map(([k, b]) => ({k, t: per.t0 + (k + 0.5) * per.bloco, v: b.s / b.n}));

    let s = `<svg viewBox="0 0 ${W} ${H}" role="img" aria-label="${texto(op.titulo)}: ${per.rotulo}">`;
    for (const f of (op.faixas ? op.faixas() : []))
      s += `<rect x="${E}" y="${Y(f.ate)}" width="${largura}" height="${Math.max(0, Y(f.de) - Y(f.ate))}" fill="${f.cor}" opacity=".12"/>`;
    for (const v of op.marcasY) {
      s += `<line x1="${E}" x2="${W - D}" y1="${Y(v)}" y2="${Y(v)}" stroke="#E6E2D6"/>`;
      s += `<text x="${E - 6}" y="${Y(v) + 4}" text-anchor="end" font-size="11" fill="#55635B">${v}</text>`;
    }
    const marca = (t, rot, forte) => {
      const x = X(t);
      s += `<line x1="${x}" x2="${x}" y1="${T}" y2="${H - B}" stroke="${forte ? "#DDD8C9" : "#EFECE3"}"/>`;
      if (rot) s += `<text x="${x + 3}" y="${H - 8}" font-size="11" fill="#55635B">${rot}</text>`;
    };
    if (g.periodo === "dia") {
      const passo = largura / 24 >= 34 ? 1 : largura / 24 >= 17 ? 2 : 3;
      for (let h = 0; h < 24; h += passo) marca(per.t0 + h * 3600, h + "h", h % 6 === 0);
    } else if (g.periodo === "semana") {
      for (let d = 0; d < 7; d++) { const t = meiaNoite(per.t0 + d * DIA + 3600); marca(t, largura / 7 >= 80 ? diaSemana(t) + " " + dataCurta(t) : diaSemana(t), true); }
    } else {
      const n = Math.round((per.t1 - per.t0) / DIA), pulo = largura / n >= 30 ? 1 : largura / n >= 16 ? 2 : 5;
      for (let d = 0; d < n; d++) {
        const t = meiaNoite(per.t0 + d * DIA + 3600), dia = new Date(t * 1000).getDate();
        marca(t, (dia - 1) % pulo === 0 && dia <= n - (pulo > 1 ? 1 : 0) ? String(dia) : "", (dia - 1) % pulo === 0);
      }
    }
    if (per.agora > per.t0 && per.agora < per.t1) s += `<line x1="${X(per.agora)}" x2="${X(per.agora)}" y1="${T}" y2="${H - B}" stroke="#8A948E"/>`;
    if (serie.length) {
      let d = "", ant = null;
      for (const p of serie) { d += (ant === null || p.k - ant > 2 ? "M" : "L") + X(p.t).toFixed(1) + " " + Y(p.v).toFixed(1); ant = p.k; }
      s += `<path d="${d}" fill="none" stroke="#1B2A22" stroke-width="2.2" stroke-linejoin="round" stroke-linecap="round"/>`;
      if (serie.length === 1) s += `<circle cx="${X(serie[0].t)}" cy="${Y(serie[0].v)}" r="3" fill="#1B2A22"/>`;
      const vs = serie.map(p => p.v), media = vs.reduce((a, b) => a + b, 0) / vs.length;
      q("[data-resumo]").textContent = "mín " + num(Math.min(...vs), casas) + " · média " + num(media, casas) + " · máx " + num(Math.max(...vs), casas) + " " + op.unidade;
    } else {
      s += `<text x="${E + largura / 2}" y="${T + altura / 2}" text-anchor="middle" font-size="13" fill="#55635B">Sem leituras neste período</text>`;
      q("[data-resumo]").textContent = "";
    }
    s += `<line class="guia" y1="${T}" y2="${H - B}" stroke="#8A948E" stroke-dasharray="3 3" visibility="hidden"/><circle class="marca-ponto" r="4" fill="#fff" stroke="#1B2A22" stroke-width="2" visibility="hidden"/></svg>`;
    alvo.innerHTML = s;
    q(".dica").innerHTML = "&nbsp;";
    g.atual = {serie, X, Y, W, bloco: per.bloco, dia: g.periodo === "dia"};
  };

  function mostrarPonto(ev) {
    const svg = q("svg"), a = g.atual;
    if (!svg || !a || !a.serie.length) return;
    const r = svg.getBoundingClientRect(), px = (ev.clientX - r.left) * a.W / r.width;
    let melhor = a.serie[0];
    for (const p of a.serie) if (Math.abs(a.X(p.t) - px) < Math.abs(a.X(melhor.t) - px)) melhor = p;
    const x = a.X(melhor.t), y = a.Y(melhor.v), guia = svg.querySelector(".guia"), m = svg.querySelector(".marca-ponto");
    guia.setAttribute("x1", x); guia.setAttribute("x2", x); guia.setAttribute("visibility", "visible");
    m.setAttribute("cx", x); m.setAttribute("cy", y); m.setAttribute("visibility", "visible");
    const ini = new Date((melhor.t - a.bloco / 2) * 1000), hora = d => d.toLocaleTimeString("pt-BR", {hour: "2-digit", minute: "2-digit"});
    const quando = a.dia ? hora(ini) : ini.toLocaleDateString("pt-BR", {weekday: "short", day: "2-digit", month: "2-digit"}).replace(".", "") + " " + hora(ini);
    q(".dica").textContent = quando + ": " + num(melhor.v, casas + 1) + " " + op.unidade;
  }
  q("[data-svg]").addEventListener("pointermove", mostrarPonto);
  q("[data-svg]").addEventListener("pointerdown", mostrarPonto);
  q(".periodos").onclick = ev => { const b = ev.target.closest("button"); if (!b) return; g.periodo = b.dataset.p; g.desloc = 0; g.desenhar(); };
  q("[data-antes]").onclick = () => { g.desloc--; g.desenhar(); };
  q("[data-depois]").onclick = () => { if (g.desloc < 0) g.desloc++; g.desenhar(); };
  let espera = 0;
  window.addEventListener("resize", () => { clearTimeout(espera); espera = setTimeout(() => !raiz.closest(".oculto") && g.desenhar(), 150); });
  g.limpar = () => g.cache.clear();
  return g;
}
