# Comum: o que todos os módulos compartilham

Esta pasta é igual no **Ninho**, no **Bem-te-vi** e no **Sabiá Lite** (e, quando migrar, no João-de-Barro).
A original fica no repositório [ninho](https://github.com/jordan-malovini/ninho); os outros têm uma cópia.

**Não edite a cópia nos outros repositórios.** Mude aqui no Ninho e depois, em cada módulo, rode:

```
python tools/atualizar_comum.py
```

O script baixa a pasta `comum/` da `main` do Ninho e troca a cópia local. Depois é só compilar.

## Por que a original fica no Ninho

- O Ninho é a central: ele **usa todas as guias** (Solo, Clima, Rega), então é ali que tudo precisa existir junto.
- Não precisa de mais um repositório nem de submódulo do Git, que confunde na hora de clonar.
- Cada repositório continua compilando sozinho, sem internet, porque a cópia está dentro dele.

## O que tem aqui

| Pasta | Conteúdo |
| --- | --- |
| `pagina/base.html`, `base.css`, `base.js` | Casca da página: logo, barra lateral, guias embaixo, Ajustes com senha, barra Salvar, modo demonstração |
| `pagina/grafico.js` | Gráfico Dia/Semana/Mês com ‹ › (veio do João-de-Barro) |
| `pagina/ajustes/` | Grupos de Ajustes iguais em todos: Identificação, Rede, Data e hora, Nuvem, Segurança, Sistema |
| `pagina/guias/` | Guias que mais de um módulo usa: **Solo** (João-de-Barro), **Clima** (Bem-te-vi), **Rega** (Sabiá Lite), Histórico |
| `firmware/montar_pagina.py` | Junta a página antes de compilar e gera `include/modulo_gerado.h` |
| `firmware/ComumLogica/` | Mensagem de rádio de 16 bytes, textos e ajustes comuns (testável no computador) |
| `firmware/ComumRede/` | No ESP32: rede própria + Wi-Fi da casa, página, senha, ajustes, hora, atualizar pelo Wi-Fi |
| `VERSAO` | Versão desta pasta (sobe a cada mudança) |

## Como um módulo usa

Cada módulo tem `firmware/pagina/modulo.json`:

```json
{
  "nome": "Bem-te-vi", "marca": "BEM-TE-VI", "subtitulo": "Estação meteorológica",
  "chave": "bemtevi", "mdns": "bemtevi", "prefixo_ap": "BemTeVi",
  "firmware_app": "bem-te-vi-esp32c6-app.bin",
  "senha_padrao": "bemtevi1234", "senha_wifi_padrao": "bemtevi1234",
  "guias": [{"id": "painel", "titulo": "Painel"}, {"id": "clima", "titulo": "Clima"}],
  "ajustes": ["identificacao", "rede", "data-hora", "seguranca", "sistema"]
}
```

- **Guias:** para cada `id`, o montador procura `firmware/pagina/<id>.html` e `.js` no módulo; se não achar, usa `comum/pagina/guias/<id>`. A guia própria de um módulo fica no módulo; a que outro módulo também usa vem para cá.
- **Ajustes:** o mesmo, em `firmware/pagina/ajustes/<nome>.html`. Todo campo com `data-campo="nome_no_json"` é lido e preenchido sozinho.
- **Painel:** cada módulo tem o seu (`firmware/pagina/painel.html`).
- **Firmware:** o `main.cpp` chama `comum::iniciar(ganchos)` e `comum::atender()`. Os ganchos acrescentam os campos do módulo em `/api/estado` e `/api/config`, e endereços próprios.

## O que cada guia espera do `/api/estado`

| Guia | Campo | Formato |
| --- | --- | --- |
| Solo | `solo` | lista `[{id, nome, umidade, estado, bateria, tempo}]` (um sensor ou vários) |
| Clima | `clima` | `{temperatura, umidade, pressao, luz, chuva_hoje_mm, vento_ms, rajada_ms, direcao_graus, raio_km, raios_hoje, tempo}` (campo ausente = sensor que não existe) |
| Rega | `rega` | `{bomba, setores: [{n, nome, ligado, restante_s}], fila: [n], proxima}` |

Assim o João-de-Barro sozinho manda `solo` com um sensor e o Ninho manda `solo` com todos, e a mesma guia mostra os dois.

## Mensagem de rádio

`ComumLogica/src/Mensagem.h`: 16 bytes, igual no ESP-NOW e no LoRa. O tipo 1 (solo) é o mesmo da
[proposta do João-de-Barro](https://github.com/jordan-malovini/joao-de-barro/blob/main/docs/comunicacao-sabia.md);
os tipos de clima, vento e rega são novos. Ainda é proposta: muda até o primeiro teste de rádio.
