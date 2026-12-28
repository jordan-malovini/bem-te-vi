# Google Drive: um script para o sítio todo

Todos os módulos de um dono mandam para **a mesma conta do Google**, por **um único script**. Ele cria uma pasta para cada módulo, e o painel lê todas elas juntas.

```
SITIO/
  BEM-TE-VI/      planilha por semana: "BEM-TE-VI Estação 2026-S50"
  SABIA-LITE/     planilha por semana: "SABIA-LITE 2026-S50"
  JOAO DE BARRO/  planilha por mês, todos os pontos juntos: "JOAO DE BARRO 2026-12"
  NINHO/          o resumo do Ninho: "NINHO 2026-12"
```

| Arquivo | O que é | Acesso |
|---|---|---|
| `Sitio.gs` | **Recebe** os dados de todos os módulos e grava no Drive | Qualquer pessoa |
| `Painel.gs` + `Painel.html` | **Mostra** os gráficos de todos os módulos | Somente eu |

## Quem manda o quê

- O módulo que tem Wi-Fi manda os próprios dados, direto.
- O João-de-Barro que só fala pelo rádio manda pelo Ninho, que encaminha ao mesmo script. Se a mesma leitura chegar pelos dois caminhos, ela entra uma vez só (vale ponto + dia + hora).
- Reenviar um dia não duplica: as linhas daquele dia são trocadas.

## Instalar (uma vez)

### 1. O script que recebe

1. Em [script.google.com](https://script.google.com), clique em **Novo projeto** e dê o nome `SITIO`.
2. Apague o que estiver no editor e cole o conteúdo de `Sitio.gs`.
3. **Implantar → Nova implantação → App da Web**. "Executar como": **Eu**. "Quem pode acessar": **Qualquer pessoa** (sem isso os módulos recebem erro 401).
4. Autorize o Drive e as planilhas e copie o **URL do app da Web** (termina em `/exec`).
5. Cole **esse mesmo endereço** em Ajustes → Nuvem de cada módulo e ligue "Enviar ao Google Drive".

Abrindo o endereço no navegador aparece `{"ok":true,"servico":"SITIO",...}` e a pasta `SITIO` é criada.

Na autorização o Google também pede para "enviar e-mail como você" e rodar sozinho de hora em hora: é para o e-mail de alerta, que só funciona se você ligar (abaixo).

### E-mail de alerta (opcional)

Hoje quem usa é o **Sabiá Lite**: avisa quando uma rega não acontece, quando a rega fica pausada demais, quando o aparelho reinicia por erro e quando ele fica **3 horas sem dar sinal** (e de novo quando volta).

1. No editor do script `SITIO`, escolha a função `instalarAlertas` e clique em **Executar**. Autorize o que o Google pedir. Deve chegar o e-mail "SITIO: alertas instalados" (olhe também no spam).
2. Se o script já estava publicado com o código antigo: **Implantar → Gerenciar implantações**, no lápis, "Versão: Nova versão", **Implantar**. O endereço continua o mesmo. Faça o passo 1 **antes**: publicar sem autorizar o e-mail pode parar o recebimento dos dados.
3. No Sabiá Lite, em Ajustes → Registro e nuvem, ligue "E-mail de alerta", salve e toque em **Mandar e-mail de teste**.

Para mandar para outro e-mail, preencha `EMAIL_DESTINO` no começo do script (e publique uma versão nova). São no máximo 12 alertas por dia por módulo.

### 2. O painel

1. Outro projeto novo, com o nome `SITIO Painel`.
2. No `Código.gs`, cole o conteúdo de `Painel.gs`.
3. **+** ao lado de "Arquivos" → **HTML**, nome `Painel` (sem `.html`), e cole o conteúdo de `Painel.html`.
4. **Implantar → App da Web**, "Executar como": **Eu**, "Quem pode acessar": **Somente eu**.

O painel tem uma aba por módulo que existir no Drive:
- **Bem-te-vi:** o clima e o solo;
- **Sabiá Lite:** as regas por setor dos últimos 7 dias;
- **Solo:** os João-de-Barro;
- **Tudo:** todos os módulos juntos.

## Se você já usava os scripts antigos (um por módulo)

Os dados antigos continuam valendo: se a pasta `BEM-TE-VI` (ou outra) já existir solta no Drive, o script único continua gravando nela, e o painel lê dela.

O firmware novo diz no endereço quem está mandando (`&modulo=...&nome=...`). Com firmware antigo, o João-de-Barro e o Ninho são reconhecidos pelo formato. Já o Bem-te-vi e o Sabiá Lite precisam do firmware novo, porque o formato dos dois é igual.

## Mudar o painel

`Painel.html` é gerado: mude a página (`firmware/pagina/grafico-geral.js` ou o estilo) no Ninho e rode `python tools/gerar_painel_sitio.py`.
