# Base comum da página e do firmware fica no Ninho

**Data:** 11/12/2026 · **Estado:** decidido

## Problema

Ninho, Bem-te-vi, Sabiá Lite e João-de-Barro têm a mesma cara (padrão do Sabiá) e boa parte do mesmo firmware:
rede própria + Wi-Fi da casa, senha dos Ajustes, hora, atualizar pelo Wi-Fi. Copiar à mão em cada repositório
faz uma correção ter de ser feita quatro vezes, e o Ninho precisa mostrar as guias de todos.

## Decisão

- Tudo o que é igual fica na pasta `comum/`: casca da página, gráfico, grupos de Ajustes, guias usadas por mais
  de um módulo (Solo, Clima, Rega) e a base do firmware (`ComumRede`, `ComumLogica`).
- A original fica no repositório **ninho**. Os outros têm uma cópia e atualizam com `python tools/atualizar_comum.py`.
- Cada módulo escolhe as guias e os grupos de Ajustes em `firmware/pagina/modulo.json`; a página é montada antes de compilar.

## Por que não um repositório só para o comum, nem submódulo do Git

- Repositório a mais para criar e manter, e o submódulo do Git confunde ao clonar e atualizar.
- Com a cópia, cada repositório compila sozinho, sem internet.
- O Ninho já precisa de todas as guias, então é o lugar natural da original.

## Consequências

- Mudou algo em `comum/`? Faça no Ninho, suba a `comum/VERSAO`, e rode o script nos outros.
- O João-de-Barro e o Sabiá Completo ainda não usam o `comum/`. O João-de-Barro pode migrar depois (a página dele foi a base).
