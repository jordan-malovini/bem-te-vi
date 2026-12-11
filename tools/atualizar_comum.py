# Atualiza a pasta comum/ a partir da main do repositório ninho.
#
#     python tools/atualizar_comum.py
#
# Baixa o ninho da main, troca a pasta comum/ local pela de lá e mostra a
# versão antiga e a nova. Depois confira com "git diff" e faça o commit.
# No próprio Ninho este script não faz nada: lá está a original.

import io
import os
import shutil
import sys
import tarfile
import urllib.request

ORIGEM = "https://codeload.github.com/jordan-malovini/ninho/tar.gz/refs/heads/main"
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DESTINO = os.path.join(RAIZ, "comum")

if os.path.basename(RAIZ) == "ninho" and not os.environ.get("FORCAR"):
    sys.exit("Este é o Ninho: a pasta comum/ daqui já é a original.")


def versao(pasta):
    try:
        with open(os.path.join(pasta, "VERSAO"), encoding="utf-8") as a:
            return a.read().strip()
    except OSError:
        return "?"


antes = versao(DESTINO)
print("Baixando comum/ do ninho...")
with urllib.request.urlopen(ORIGEM, timeout=60) as r:
    dados = r.read()
temporario = DESTINO + ".novo"
shutil.rmtree(temporario, ignore_errors=True)
with tarfile.open(fileobj=io.BytesIO(dados), mode="r:gz") as tar:
    for membro in tar.getmembers():
        partes = membro.name.split("/", 2)  # ninho-main/comum/...
        if len(partes) < 3 or partes[1] != "comum" or not (membro.isfile() or membro.isdir()):
            continue
        caminho = os.path.normpath(os.path.join(temporario, partes[2]))
        if not caminho.startswith(temporario + os.sep):
            continue  # nada fora da pasta
        if membro.isdir():
            os.makedirs(caminho, exist_ok=True)
        else:
            os.makedirs(os.path.dirname(caminho), exist_ok=True)
            with open(caminho, "wb") as saida:
                saida.write(tar.extractfile(membro).read())
if not os.path.exists(os.path.join(temporario, "VERSAO")):
    shutil.rmtree(temporario, ignore_errors=True)
    sys.exit("Não achei comum/ no ninho. Nada foi trocado.")
shutil.rmtree(DESTINO, ignore_errors=True)
os.rename(temporario, DESTINO)
print("comum/ atualizada: %s -> %s" % (antes, versao(DESTINO)))
