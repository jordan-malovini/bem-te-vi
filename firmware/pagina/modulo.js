/* Bem-te-vi: linha de diagnóstico do detector de raios em Ajustes > Estação.
   /api/estado traz "raio": {sensor, endereco, interferencias_hoje, ruido_alto_hoje}. */
registrarGuia("raioDiag", {
  estado(e) {
    const r = e.raio;
    if (!r) return;
    definir("raioDiag", !r.sensor
      ? "Não encontrado. Confira VCC (3,3 V), GND, SDA, SCL e o IRQ no GPIO 5. No monitor serial, \"i2c\" lista o que responde (o AS3935 fica em 0x01, 0x02 ou 0x03)."
      : "Encontrado em 0x" + r.endereco.toString(16).padStart(2, "0").toUpperCase() + ". Hoje: " +
        r.interferencias_hoje + " interferência(s) e " + r.ruido_alto_hoje + " aviso(s) de ruído alto.");
  },
  demo: {raio: {sensor: true, endereco: 3, interferencias_hoje: 2, ruido_alto_hoje: 0}}
});
