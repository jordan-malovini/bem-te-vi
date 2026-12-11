/* Guia CLIMA: estação meteorológica (Bem-te-vi, ou a estação do Sabiá Completo).
   /api/estado traz "clima": {temperatura, umidade, pressao, luz, chuva_hoje_mm, vento_ms, rajada_ms,
   direcao_graus, raio_km, raios_hoje, tempo}. Campo ausente = sensor que não existe.
   /api/historico?serie=temperatura&desde=&ate= traz {pontos: [[tempo, °C x10], ...]}. */
(() => {
  const RUMOS = ["N", "NE", "L", "SE", "S", "SO", "O", "NO"];
  const MEDIDAS = [
    ["temperatura", "Temperatura", v => num(v, 1) + " <span>°C</span>"],
    ["umidade", "Umidade do ar", v => num(v) + " <span>%</span>"],
    ["pressao", "Pressão", v => num(v) + " <span>hPa</span>"],
    ["chuva_hoje_mm", "Chuva hoje", v => num(v, 1) + " <span>mm</span>"],
    ["vento_ms", "Vento", (v, c) => num(v * 3.6) + " <span>km/h" + (c.direcao_graus != null ? " " + RUMOS[Math.round(c.direcao_graus / 45) % 8] : "") + "</span>"],
    ["rajada_ms", "Rajada", v => num(v * 3.6) + " <span>km/h</span>"],
    ["luz", "Luz", v => num(v) + " <span>lux</span>"],
    ["raio_km", "Raio mais perto", (v, c) => (v > 0 ? num(v) + " <span>km</span>" : "Nenhum") + (c.raios_hoje ? `<p class="suave pequeno detalhe">${c.raios_hoje} hoje</p>` : "")]
  ];
  const grafico = criarGrafico("climaGrafico", {
    titulo: "Temperatura", unidade: "°C", min: 0, max: 45, marcasY: [0, 10, 20, 30, 40], casas: 1,
    buscar: async (t0, t1) => ((await api(`/api/historico?serie=temperatura&desde=${Math.floor(t0)}&ate=${Math.floor(t1)}`)).pontos || []).map(([t, v]) => [t, v / 10])
  });
  registrarGuia("clima", {
    abrir: () => grafico.desenhar(),
    estado(e) {
      const c = e.clima;
      $("climaNumeros").innerHTML = !c ? `<div class="cartao construcao"><p class="suave">Sem estação meteorológica ligada.</p></div>` :
        MEDIDAS.filter(([k]) => c[k] != null).map(([k, nome, f]) =>
          `<div class="cartao numero"><span class="suave pequeno">${nome}</span><div class="valor">${f(c[k], c)}</div></div>`).join("");
    },
    demo: agora => ({clima: {temperatura: 27.4, umidade: 64, pressao: 1012, chuva_hoje_mm: 3.2, vento_ms: 2.5, rajada_ms: 6.1, direcao_graus: 120, luz: 42000, raio_km: 0, raios_hoje: 0, tempo: agora - 60}}),
    demoHistorico: p => {
      if (p.get("serie") !== "temperatura") return null;
      const desde = +p.get("desde"), ate = +p.get("ate"), pontos = [];
      for (let t = desde; t < ate; t += 1800) pontos.push([t, Math.round(240 + 60 * Math.sin((t - 30000) / 13751))]);
      return {pontos};
    }
  });
})();
