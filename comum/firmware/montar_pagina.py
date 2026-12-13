# COMUM - monta a página e os dados do módulo antes de compilar.
#
# Roda sozinho antes de cada compilação (extra_scripts no platformio.ini) ou à mão:
#     python ../comum/firmware/montar_pagina.py        (de dentro de firmware/)
#
# 1. Lê firmware/pagina/modulo.json (nome, guias, grupos de Ajustes).
# 2. Junta a base comum (comum/pagina) com as partes do módulo (firmware/pagina):
#    para cada guia e cada grupo de Ajustes, usa a versão do módulo se existir,
#    senão a comum. Assim o Ninho pega as guias de todos sem copiar nada.
# 3. Grava firmware/data/index.html (abre direto no navegador em modo demonstração),
#    include/pagina_gz.h (a página compactada, embutida no firmware) e
#    include/modulo_gerado.h (nome, mDNS e rede própria, para o C++ usar os mesmos).

import gzip
import json
import os
import sys

try:
    Import("env")  # noqa: F821 (fornecido pelo PlatformIO)
    FIRMWARE = env.subst("$PROJECT_DIR")  # noqa: F821
except NameError:
    FIRMWARE = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")

COMUM = os.path.join(os.path.dirname(FIRMWARE), "comum", "pagina")
MODULO = os.path.join(FIRMWARE, "pagina")


def ler(caminho):
    with open(caminho, encoding="utf-8") as arquivo:
        return arquivo.read()


def gravar_se_mudou(caminho, texto, modo="w"):
    atual = None
    if os.path.exists(caminho):
        with open(caminho, "rb" if "b" in modo else "r", **({} if "b" in modo else {"encoding": "utf-8"})) as a:
            atual = a.read()
    if atual != texto:
        os.makedirs(os.path.dirname(caminho), exist_ok=True)
        with open(caminho, modo, **({} if "b" in modo else {"encoding": "utf-8"})) as a:
            a.write(texto)
        return True
    return False


def achar(nome, pastas, obrigatorio=True):
    """Primeiro a versão do módulo, depois a comum."""
    for pasta in pastas:
        caminho = os.path.join(pasta, nome)
        if os.path.exists(caminho):
            return caminho
    if obrigatorio:
        raise SystemExit("montar_pagina: nao achei %s em %s" % (nome, pastas))
    return None


m = json.loads(ler(os.path.join(MODULO, "modulo.json")))
pastas_guia = [MODULO, os.path.join(COMUM, "guias")]
pastas_ajuste = [os.path.join(MODULO, "ajustes"), os.path.join(COMUM, "ajustes")]

links = "\n".join('    <a href="#%s" data-pagina="%s">%s</a>' % (g["id"], g["id"], g["titulo"]) for g in m["guias"])
links += '\n    <a href="#ajustes" data-pagina="ajustes">Ajustes</a>'
paginas = "\n\n".join(ler(achar(g["id"] + ".html", pastas_guia)) for g in m["guias"])
ajustes = "\n".join(ler(achar(a + ".html", pastas_ajuste)) for a in m["ajustes"])

css = ler(os.path.join(COMUM, "base.css"))
css_modulo = achar("modulo.css", [MODULO], obrigatorio=False)
if css_modulo:
    css += "\n/* --- do módulo --- */\n" + ler(css_modulo)

js = [ler(os.path.join(COMUM, "base.js")), ler(os.path.join(COMUM, "grafico.js"))]
for g in m["guias"]:
    caminho = achar(g["id"] + ".js", pastas_guia, obrigatorio=False)
    if caminho:
        js.append(ler(caminho))
# Scripts extras do módulo (modulo.json "scripts"), antes do modulo.js
for nome in m.get("scripts", []):
    js.append(ler(achar(nome, [MODULO])))
js_modulo = achar("modulo.js", [MODULO], obrigatorio=False)
if js_modulo:
    js.append(ler(js_modulo))
js.append("iniciarPagina();")

dados_js = {k: m[k] for k in ("nome", "subtitulo", "chave", "prefixo_ap", "firmware_app", "guias", "padrao") if k in m}
html = ler(os.path.join(COMUM, "base.html"))
trocas = {
    "{{CSS}}": css,
    "{{JS}}": "\n\n".join(js),
    "{{PAGINAS}}": paginas,
    "{{AJUSTES}}": ajustes,
    "{{LINKS}}": links,
    "{{CLASSE_NAV}}": "",
    "{{MODULO_JSON}}": json.dumps(dados_js, ensure_ascii=False),
    "{{TITULO}}": m["nome"],
    "{{MARCA}}": m["marca"],
    "{{MARCA_LATERAL}}": m.get("marca_lateral", m["marca"]),
    "{{SUBTITULO}}": m["subtitulo"],
}
for chave, valor in trocas.items():
    html = html.replace(chave, valor)
# Textos que aparecem dentro dos grupos comuns de Ajustes
for chave, valor in {"{{NOME}}": m["nome"], "{{MDNS}}": m["mdns"], "{{FIRMWARE_APP}}": m["firmware_app"]}.items():
    html = html.replace(chave, valor)
if "{{" in html:
    resto = html[html.index("{{"):][:40]
    raise SystemExit("montar_pagina: marcador sem valor: " + resto)

if gravar_se_mudou(os.path.join(FIRMWARE, "data", "index.html"), html):
    print("Pagina montada: data/index.html (%d bytes)" % len(html.encode("utf-8")))

dados = gzip.compress(html.encode("utf-8"), compresslevel=9, mtime=0)
linhas = [
    "// Gerado por comum/firmware/montar_pagina.py. Nao edite.",
    "#pragma once",
    "#include <stddef.h>",
    "#include <stdint.h>",
    "",
    "const size_t PAGINA_GZ_TAMANHO = %d;" % len(dados),
    "const uint8_t PAGINA_GZ[] = {",
]
for i in range(0, len(dados), 20):
    linhas.append("  " + ",".join(str(b) for b in dados[i:i + 20]) + ",")
linhas.append("};")
if gravar_se_mudou(os.path.join(FIRMWARE, "include", "pagina_gz.h"), "\n".join(linhas) + "\n"):
    print("Pagina embutida: %d bytes (gzip)" % len(dados))

cabecalho = "\n".join([
    "// Gerado por comum/firmware/montar_pagina.py a partir de firmware/pagina/modulo.json. Nao edite.",
    "#pragma once",
    '#define MODULO_NOME "%s"' % m["nome"],
    '#define MODULO_CHAVE "%s"' % m["chave"],
    '#define MODULO_MDNS "%s"' % m["mdns"],
    '#define MODULO_PREFIXO_AP "%s"' % m["prefixo_ap"],
    '#define MODULO_FIRMWARE_APP "%s"' % m["firmware_app"],
    '#define MODULO_SENHA_PADRAO "%s"' % m["senha_padrao"],
    '#define MODULO_SENHA_WIFI_PADRAO "%s"' % m["senha_wifi_padrao"],
    "",
])
gravar_se_mudou(os.path.join(FIRMWARE, "include", "modulo_gerado.h"), cabecalho)
