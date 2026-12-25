/* Guia CLIMA: estação meteorológica (Bem-te-vi, ou a estação do Sabiá Completo).
   /api/estado traz "clima": {temperatura, umidade, pressao, luz, chuva_hoje_mm, vento_ms, rajada_ms,
   direcao_graus, raio_km (o mais perto na última meia hora; 0 = nenhum, 1 = em cima), raios_hoje,
   raios_hora, raio_tendencia ("aproximando", "afastando" ou "parada"), tempo}. Campo ausente = sensor que não existe.
   /api/historico?serie=X&desde=&ate= traz {pontos: [[tempo, valor x10], ...]}, com X em temperatura,
   temperatura_min, umidade, pressao, luz, chuva (mm em cada ponto, não o total do dia), vento e rajada (m/s),
   raio (um ponto por raio, em km; só no Dia), raios (quantos por dia) e raio_min (o mais perto do dia, km). */
(() => {
  // Demonstração: em alguns dias uma tempestade passa entre 4h e 8h, chegando de 37 km até perto e indo embora.
  const DEGRAUS = [1, 5, 6, 8, 10, 12, 14, 17, 20, 24, 27, 31, 34, 37, 40];
  function tempestade(dia0) {
    const n = Math.round(dia0 / DIA), sorte = Math.abs((Math.sin(n * 7.13) * 9871.31) % 1);
    if (sorte < 0.35) return [];
    const lista = [], total = 15 + Math.round(sorte * 40);
    for (let i = 0; i < total; i++) {
      const f = i / total, longe = Math.abs(f - 0.55) * 2;  // 1 no começo e no fim, 0 no meio
      const km = 3 + longe * 34 + 4 * Math.sin(i * 3.7 + n);
      lista.push([dia0 + 4 * 3600 + f * 4 * 3600, DEGRAUS.reduce((a, b) => Math.abs(b - km) < Math.abs(a - km) ? b : a)]);
    }
    return lista;
  }
  function demoRaios(serie, desde, ate) {
    const pontos = [];
    for (let d = meiaNoite(desde); d < ate; d = meiaNoite(d + DIA + 3600)) {
      const lista = tempestade(d).filter(([t]) => t >= desde && t < ate && t < Date.now() / 1000);
      if (serie === "raio") lista.forEach(([t, km]) => pontos.push([t, km * 10]));
      else if (serie === "raios" && d + 43200 >= desde && d + 43200 < ate) pontos.push([d + 43200, lista.length * 10]);
      else if (serie === "raio_min" && lista.length) pontos.push([d + 43200, Math.min(...lista.map(x => x[1])) * 10]);
    }
    return pontos;
  }
  const RUMOS = ["N", "NE", "L", "SE", "S", "SO", "O", "NO"];
  const MEDIDAS = [
    ["temperatura", "Temperatura", v => num(v, 1) + " <span>°C</span>"],
    ["umidade", "Umidade do ar", v => num(v) + " <span>%</span>"],
    ["pressao", "Pressão", v => num(v) + " <span>hPa</span>"],
    ["chuva_hoje_mm", "Chuva hoje", v => num(v, 1) + " <span>mm</span>"],
    ["vento_ms", "Vento", (v, c) => num(v * 3.6) + " <span>km/h" + (c.direcao_graus != null ? " " + RUMOS[Math.round(c.direcao_graus / 45) % 8] : "") + "</span>"],
    ["rajada_ms", "Rajada", v => num(v * 3.6) + " <span>km/h</span>"],
    ["luz", "Luz", v => num(v) + " <span>lux</span>"],
    ["raio_km", "Raio mais perto", (v, c) => (!v ? "Nenhum" : v <= 1 ? "Em cima" : num(v) + " <span>km</span>") +
      ((d => d ? `<p class="suave pequeno detalhe">${d}</p>` : "")([
        c.raios_hora ? c.raios_hora + " na última hora" : "", c.raio_tendencia || "", c.raios_hoje ? c.raios_hoje + " hoje" : ""
      ].filter(Boolean).join(" · ")))]
  ];
  // Mesmos gráficos e cores da guia Clima do Sabiá. Valores do /api/historico vêm x10.
  const serie = nome => async (t0, t1) =>
    ((await api(`/api/historico?serie=${nome}&desde=${Math.floor(t0)}&ate=${Math.floor(t1)}`)).pontos || []).map(([t, v]) => [t, v / 10]);
  const kmh = nome => async (t0, t1) => (await serie(nome)(t0, t1)).map(([t, v]) => [t, v * 3.6]);
  const grafico = criarGraficos("climaGrafico", [
    {titulo: "Chuva", unidade: "mm", tipo: "barras", casas: 1, vazio: "Sem chuva neste período",
     series: [{cor: "#2B6CA3", juntar: "soma", buscar: serie("chuva")}]},
    {titulo: "Temperatura", unidade: "°C", casas: 1, folga: 1,
     resumo: ([max, min]) => (max.length ? "máx " + num(Math.max(...max), 1) : "") + (min.length ? " · mín " + num(Math.min(...min), 1) : "") + " °C",
     series: [{nome: "Máxima", cor: "#B7791F", juntar: "max", buscar: serie("temperatura")},
              {nome: "Mínima", cor: "#2B6CA3", juntar: "min", buscar: serie("temperatura_min")}]},
    {titulo: "Umidade do ar", unidade: "%", casas: 0, folga: 3, vazio: "Sem leituras de umidade neste período",
     series: [{cor: "#2F855A", buscar: serie("umidade")}]},
    {titulo: "Pressão", unidade: "hPa", casas: 0, folga: 1, vazio: "Sem leituras de pressão neste período",
     series: [{cor: "#6B46C1", buscar: serie("pressao")}]},
    {titulo: "Vento e rajada", unidade: "km/h", casas: 0, zero: true, vazio: "Sem leituras de vento neste período",
     resumo: ([v, r]) => (v.length ? "média " + num(v.reduce((a, b) => a + b, 0) / v.length) : "") + (r.length ? " · rajada máx " + num(Math.max(...r)) : "") + " km/h",
     series: [{nome: "Vento", cor: "#2C7A7B", buscar: kmh("vento")},
              {nome: "Rajada", cor: "#9C4221", juntar: "max", buscar: kmh("rajada")}]},
    // Raio: no Dia, um ponto por raio (hora x distância): descendo = tempestade chegando.
    // Na Semana e no Mês, quantos raios por dia. Só aparece com detector de raios.
    {titulo: "Raios", unidade: "km de distância", tipo: "pontos", min: 0, max: 40, marcasY: [0, 10, 20, 30, 40], casas: 0,
     rotuloY: v => v ? num(v) : "perto", quando: () => !!(app.estado && app.estado.clima && app.estado.clima.raio_km != null),
     vazio: "Nenhum raio neste dia", textoValor: v => v <= 1 ? "raio em cima" : "raio a " + num(v) + " km",
     resumo: ([km]) => km.length ? (km.length === 1 ? "1 raio" : km.length + " raios") + " · mais perto " + (Math.min(...km) <= 1 ? "em cima" : num(Math.min(...km)) + " km") : "",
     series: [{cor: "#C05621", buscar: serie("raio")}],
     longo: {titulo: "Raios por dia", unidade: "", tipo: "barras", min: null, max: null, marcasY: null, rotuloY: null, vazio: "Nenhum raio neste período",
       textoValor: (v, i) => i ? "o mais perto " + (v <= 1 ? "em cima" : "a " + num(v) + " km") : (v === 1 ? "1 raio" : num(v) + " raios"),
       resumo: ([n]) => "total " + num(n.reduce((a, b) => a + b, 0)) + " raios",
       series: [{cor: "#C05621", juntar: "max", buscar: serie("raios")}, {oculta: true, juntar: "min", buscar: serie("raio_min")}]}},
    {titulo: "Luz", unidade: "lux", tipo: "barras", casas: 0, vazio: "Sem leituras de luz neste período",
     resumo: ([l]) => l.length ? "máx " + num(Math.max(...l)) + " lux" : "",
     series: [{cor: "#D69E2E", juntar: "max", buscar: serie("luz")}]}
  ]);
  registrarGuia("clima", {
    abrir: () => grafico.desenhar(),
    estado(e) {
      const c = e.clima;
      // O gráfico de raio só existe com detector: redesenha quando isso muda (ou na primeira notícia da placa).
      const temRaio = !!(c && c.raio_km != null);
      if (temRaio !== grafico.temRaio && !$("clima").classList.contains("oculto")) grafico.desenhar();
      grafico.temRaio = temRaio;
      const velho = c && c.tempo > HORA_MINIMA && e.agora - c.tempo > 900;
      $("climaNumeros").innerHTML = !c ? `<div class="cartao construcao"><p class="suave">Sem estação meteorológica ligada.</p></div>` :
        (velho ? `<p class="aviso" style="grid-column:1/-1">Sem notícia nova da estação: os números são de ${ha(e.agora - c.tempo)}.</p>` : "") +
        MEDIDAS.filter(([k]) => c[k] != null).map(([k, nome, f]) =>
          `<div class="cartao numero"><span class="suave pequeno">${nome}</span><div class="valor">${f(c[k], c)}</div></div>`).join("");
    },
    demo: agora => ({clima: {temperatura: 27.4, umidade: 64, pressao: 1012, chuva_hoje_mm: 3.2, vento_ms: 2.5, rajada_ms: 6.1, direcao_graus: 120, luz: 42000,
      raio_km: 8, raios_hora: 14, raio_tendencia: "aproximando", raios_hoje: 37, tempo: agora - 60}}),
    demoHistorico: p => {
      // Um dia de exemplo que se repete: calor à tarde, chuva no fim da tarde, vento à tarde.
      const desde = +p.get("desde"), ate = +p.get("ate"), pontos = [];
      const hora = t => { const d = new Date(t * 1000); return d.getHours() + d.getMinutes() / 60; };
      const diaN = t => Math.floor(t / DIA), sorte = t => (Math.sin(diaN(t) * 12.9898) * 43758.5453) % 1;
      const onda = t => Math.sin((hora(t) - 9) / 24 * 2 * Math.PI);  // 1 às 15h, -1 às 3h
      const valor = {
        temperatura: t => 24 + 6 * onda(t) + 2 * sorte(t),
        temperatura_min: t => 23.5 + 6 * onda(t) + 2 * sorte(t),
        umidade: t => 72 - 20 * onda(t),
        pressao: t => 1012 + 2 * Math.sin(hora(t) / 12 * Math.PI) + 3 * sorte(t),
        luz: t => Math.max(0, 80000 * Math.sin((hora(t) - 6) / 12 * Math.PI)),
        chuva: t => Math.abs(sorte(t)) > 0.45 && hora(t) >= 16 && hora(t) < 18 ? 0.8 * Math.abs(sorte(t)) : 0,
        vento: t => Math.max(0.3, 1.8 + 1.4 * onda(t)),
        rajada: t => Math.max(1, 4 + 2.5 * onda(t))
      }[p.get("serie")];
      if (p.get("serie").startsWith("raio")) return {pontos: demoRaios(p.get("serie"), desde, ate)};
      if (!valor) return null;
      for (let t = desde - desde % 600; t < ate; t += 600) pontos.push([t, Math.round(valor(t) * 10)]);
      return {pontos};
    }
  });
})();
