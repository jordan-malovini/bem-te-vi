# Origem

Copiado do [Sabiá](https://github.com/jordan-malovini/sabia) (`firmware/lib/Irrigacao`, commit `24a906a`), a mesma
cópia do Sabiá Lite. O Bem-te-vi usa só o **registro** (`Registro.h`): o formato das linhas de cada dia (T, C, E) e do
resumo. Assim o mesmo script do Drive e o mesmo painel leem o Sabiá e o Bem-te-vi. O resto da pasta (rega) fica sem uso
e não entra no programa gravado.

A ideia é mover esta pasta para `comum/` e todos os módulos usarem a mesma, para uma correção valer em todos.
