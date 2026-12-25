# Envio do registro ao Google Drive

O BEM-TE-VI pode mandar o registro de cada dia para uma planilha no Google Drive. Quem recebe é um pequeno programa (Google Apps Script) que roda na sua conta do Google, de graça: o script do sítio, [`comum/drive/Sitio.gs`](../comum/drive/Sitio.gs).

**Estado:** testado com uma conta de verdade em 03/12/2026, pelo botão "Enviar agora". O envio automático depois da meia-noite ainda está em observação.

## Como funciona

- Depois da meia-noite, a estação envia o arquivo do dia que acabou (chuva, clima e eventos).
- O script grava as linhas numa planilha por semana (`BEM-TE-VI Estação 2026-S50`, por exemplo), na pasta `SITIO/BEM-TE-VI` do seu Drive (se você já tinha a pasta `BEM-TE-VI` solta, ele continua nela).
- A estação só considera o dia enviado quando o script responde que gravou. Enquanto não responde, o arquivo fica na memória da placa e o envio é tentado de novo (por até 60 dias).
- Reenviar o mesmo dia não duplica linhas.
- Sem internet nada se perde: a estação não depende do envio, e os arquivos ficam esperando.

## Instalar o script (uma vez)

Só uma vez para o sítio todo: siga [comum/drive/README.md](../comum/drive/README.md) (um script só para todos os módulos, que grava o desta estação na pasta `SITIO/BEM-TE-VI`). Se você já instalou para outro módulo, é o mesmo endereço.

## Ligar na estação

Na página do BEM-TE-VI, em **Ajustes → Nuvem**:

1. Cole o endereço em "Endereço do Apps Script".
2. Ligue "Enviar ao Google Drive".
3. Escolha de quantas em quantas horas a estação confere se há dias a enviar (aceita fração: 0,1 h = 6 min).
4. Salve.
5. Para testar na hora, toque em **Enviar agora**: vai o registro de hoje até o momento.

Em Ajustes → Nuvem aparece o último envio ou o motivo da última falha.

## Painel no computador

Para ver as planilhas em gráficos, use [`tools/painel`](../tools/painel/README.md).

## Cuidados

- **O endereço é a chave.** Quem tiver o endereço consegue gravar linhas na sua planilha (não consegue ler nada). Não publique o endereço. Se vazar, crie uma nova implantação e troque nos ajustes.
- A estação não confere o certificado do Google ao enviar. Os dados não são sigilosos, mas é bom saber.
- Se mudar o código do script, é preciso criar uma **nova versão** da implantação para valer.

## Formato da planilha

| Coluna | Conteúdo |
| --- | --- |
| dia | data do registro |
| tipo | `chuva`, `clima`, `rega`, `evento` ou `raio` (valor1 = distância em km, 1 = em cima; valor2 = energia, número relativo) |
| hora | hora do acontecimento |
| valor1 a valor5 | chuva: mm no intervalo de 10 min. Clima: máxima, mínima, umidade, pressão e luz da hora. Rega: setor e segundos. Evento: o texto. |
