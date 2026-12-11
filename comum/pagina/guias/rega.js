/* Guia REGA: controlador de irrigação (Sabiá Lite; no Ninho, o Sabiá Lite pelo rádio).
   /api/estado traz "rega": {bomba, setores: [{n, nome, ligado, restante_s}], fila: [n], proxima}.
   POST /api/rega {setor, minutos} liga (entra na fila); POST /api/rega {parar: true} para tudo. */
(() => {
  registrarGuia("rega", {
    estado(e) {
      const r = e.rega;
      if (!r) { $("regaSetores").innerHTML = `<p class="suave">Sem controlador de rega ligado.</p>`; return; }
      $("regaBomba").textContent = "Bomba " + (r.bomba ? "ligada" : "desligada");
      $("regaBomba").className = r.bomba ? "chip" : "chip alerta";
      $("regaSetores").innerHTML = r.setores.map(s => `<div class="item"><span><b>${s.n}</b> · ${texto(s.nome)}</span>` +
        `<span class="${s.ligado ? "" : "suave"}">${s.ligado ? "regando · " + Math.ceil(s.restante_s / 60) + " min" : (r.fila || []).includes(s.n) ? "na fila" : "parado"}</span></div>`).join("");
      const opcoes = r.setores.map(s => `<option value="${s.n}">${s.n} · ${texto(s.nome)}</option>`).join("");
      if ($("regaSetor").innerHTML !== opcoes) $("regaSetor").innerHTML = opcoes;
      $("regaProxima").textContent = r.proxima ? "Próxima rega automática: " + r.proxima : "";
    },
    demo: () => ({rega: {bomba: true, fila: [3], proxima: "amanhã, 06:00", setores: [1, 2, 3, 4, 5, 6, 7, 8].map(n => ({n, nome: "Setor " + n, ligado: n === 2, restante_s: n === 2 ? 840 : 0}))}})
  });
  $("btnRegar").onclick = async () => {
    if (!token) { toast("Entre em Ajustes com a senha primeiro."); return; }
    try { await api("/api/rega", {setor: Number($("regaSetor").value), minutos: Number($("regaMin").value)}); toast("Pedido enviado."); atualizar(); } catch (e) { toast(e.message); }
  };
  $("btnPararTudo").onclick = () => confirmar("Parar toda a rega?", "Os setores e a bomba desligam e a fila é apagada.", "Parar", async () => {
    try { await api("/api/rega", {parar: true}); toast("Rega parada."); atualizar(); } catch (e) { toast(e.message); }
  });
})();
