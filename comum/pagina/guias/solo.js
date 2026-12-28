/* Guia SOLO: sensores de umidade do João-de-Barro.
   /api/estado traz "solo": [{id, nome, umidade, estado, bateria, tempo, falha}] (um ou vários sensores;
   falha = sensor com defeito, como fio solto: vem sem umidade).
   /api/historico?serie=solo-<id>&desde=&ate= traz {pontos: [[tempo, umidade x10], ...]}. */
(() => {
  const NOMES = {encharcado: "Encharcado", ideal: "Ideal", atencao: "Atenção", critico: "Crítico"};
  const BATERIA = {boa: "Boa", media: "Média", fraca: "Fraca"};
  let escolhido = null;
  const limites = () => (app.estado && app.estado.solo_limites) || {encharcado: 85, atencao: 45, critico: 30};
  const grafico = criarGrafico("soloGrafico", {
    titulo: "Umidade do solo", unidade: "%", min: 0, max: 100, marcasY: [0, 25, 50, 75, 100], diasGuardados: 75,
    faixas: () => { const L = limites(); return [{de: L.encharcado, ate: 100, cor: "#2B6CA3"}, {de: L.atencao, ate: L.encharcado, cor: "#2F6B4F"}, {de: L.critico, ate: L.atencao, cor: "#B7791F"}, {de: 0, ate: L.critico, cor: "#B42318"}]; },
    limites: () => { const L = limites(); return [
      {valor: L.encharcado, cor: "#2B6CA3", nome: "Encharcado", acima: true}, {valor: L.encharcado, cor: "#2F6B4F", nome: "Ideal"},
      {valor: L.atencao, cor: "#B7791F", nome: "Atenção"}, {valor: L.critico, cor: "#B42318", nome: "Crítico"}]; },
    legenda: [{nome: "Encharcado", cor: "var(--agua)"}, {nome: "Ideal", cor: "var(--destaque)"}, {nome: "Atenção", cor: "var(--calor)"}, {nome: "Crítico", cor: "var(--erro)"}],
    buscar: async (t0, t1) => escolhido == null ? [] :
      ((await api(`/api/historico?serie=solo-${escolhido}&desde=${Math.floor(t0)}&ate=${Math.floor(t1)}`)).pontos || []).map(([t, u]) => [t, u / 10])
  });
  $("soloSensor").onchange = () => { escolhido = $("soloSensor").value; grafico.limpar(); grafico.desenhar(); };

  registrarGuia("solo", {
    abrir: () => grafico.desenhar(),
    estado(e) {
      const lista = e.solo || [];
      // No computador os cartões dividem a linha: 2 = meio a meio, até 5 por linha.
      $("soloSensores").style.setProperty("--colunas", Math.max(1, Math.min(5, lista.length)));
      $("soloSensores").style.setProperty("--colunas-cel", Math.max(1, Math.min(2, lista.length)));
      $("soloSensores").innerHTML = lista.length ? lista.map(s => `
        <div class="cartao estado ${s.falha ? "critico" : texto(s.estado)}">
          <div class="linha"><span class="suave">${texto(s.nome)}</span><span class="selo">${s.falha ? "Defeito: confira o fio" : NOMES[s.estado] || "Sem leitura"}</span></div>
          <div class="valor">${s.umidade == null ? "–" : num(s.umidade, s.umidade < 100 ? 1 : 0)}<span>%</span></div>
          <div class="barra"><div style="width:${Math.max(0, Math.min(100, s.umidade || 0))}%"></div></div>
          <p class="suave pequeno">${s.tempo ? ha(e.agora - s.tempo) : "sem leitura"}${s.bateria ? " · bateria " + (BATERIA[s.bateria] || s.bateria) : ""}</p>
        </div>`).join("") : `<div class="cartao construcao"><p class="suave">Nenhum sensor de solo ainda.</p></div>`;
      const opcoes = lista.map(s => `<option value="${texto(s.id)}">${texto(s.nome)}</option>`).join("");
      if ($("soloSensor").innerHTML !== opcoes) $("soloSensor").innerHTML = opcoes;
      $("soloEscolha").classList.toggle("oculto", lista.length < 2);
      if (escolhido == null && lista.length) { escolhido = String(lista[0].id); $("soloSensor").value = escolhido; grafico.limpar(); if (app.pagina === "solo") grafico.desenhar(); }
    },
    demo: agora => ({solo: [
      {id: 1, nome: "Café gotejo", umidade: 58.4, estado: "ideal", bateria: "boa", tempo: agora - 600},
      {id: 2, nome: "Café alto", umidade: 38.2, estado: "atencao", bateria: "media", tempo: agora - 1500}]}),
    demoHistorico: p => {
      if (!String(p.get("serie")).startsWith("solo")) return null;
      const desde = +p.get("desde"), ate = +p.get("ate"), pontos = [];
      for (let t = desde; t < ate; t += 1800) pontos.push([t, Math.round(550 + 120 * Math.sin(t / 43200))]);
      return {pontos};
    }
  });
})();
