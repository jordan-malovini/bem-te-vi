# Changelog

## [0.1] - em desenvolvimento

### Corrigido (24/12/2026): revisão do ecossistema
- Rajada falsa quando o programa fica ocupado (ex.: enviando ao Drive): os pulsos do atraso são divididos pelos
  segundos que passaram.
- Aviso de rádio: sem a medida, vai "sem valor" (antes: temperatura 0); sem detector de raios, não diz "nenhum raio".
  Vai pela interface do Wi-Fi que estiver ligada, e o `/api/estado` diz o número de rádio (o Ninho junta os dois).
- Contadores do raio zeram à meia-noite daqui (antes, às 21 h).
- Envio ao Drive: um dia que não deu para ler agora é tentado de novo. Script único do sítio (`comum/drive`).
- Placa N16R8 com os 16 MB (duas partições de 6 MB para o programa); a atualização recusa arquivo de placa menor.
- Base comum 0.5.0: não trava ao ligar sem o módulo LoRa; a página não congela sem internet; atualização só com
  senha e só do próprio módulo; hora aceita só de quem pode.
- Um dia do registro que não puder ser lido não trava o envio dos outros ao Drive.

### Adicionado (13/12/2026): ajustes pelo rádio
- O Bem-te-vi passa a ouvir o ESP-NOW: manda os ajustes dele ao Ninho quando pedido e aplica os ajustes novos que o
  Ninho manda em pedaços (os mesmos da página, com as mesmas conferências).
- Base comum 0.4.0: ajustes pelo rádio em pedaços (`ComumLogica/src/Ajustes.h`, com testes) e o lado do módulo
  (`ComumRede/src/AjustesRadio.h`); `lerConfig()` e `aplicarConfig()` na base, usados pela página e pelo rádio.

### Mudado (13/12/2026)
- Página pronta para aparecer dentro do Ninho: endereços relativos ("./api/...", funcionam direto e pelo Ninho em
  `/m/<n>/`) e `?embutido` no endereço mostra só os Ajustes, sem menu. O Ninho usa isso em Ajustes de cada módulo,
  com a mesma tela daqui, em vez de um formulário próprio.

### Adicionado (13/12/2026): detector de raios AS3935 (ainda não testado na placa)
- `src/detector_raio.cpp`: acha o AS3935 no I2C (0x03, 0x02 ou 0x01), calibra o oscilador ao ligar e lê cada
  aviso pelo IRQ no GPIO 5 (sem o fio, lê a cada 0,5 s). Raio, interferência e ruído alto.
- Contas em `lib/Medidas/src/Raio.h`, com testes: distância e energia do chip, os raios da última hora, o mais
  perto da última meia hora e se a tempestade está aproximando, afastando ou parada.
- Registro: cada raio vira `D;HH:MM;km;energia` no arquivo do dia (vai ao Drive como tipo `raio`), até 1000 por
  dia; o total do dia vai para `/raios.csv`. `/api/historico`: `raio`, `raios` e `raio_min`.
- `/api/estado`: `clima.raio_km`, `raios_hoje`, `raios_hora`, `raio_tendencia`, `raio_ultimo` e `raio` (diagnóstico).
- Página: gráfico Raios (pontos no Dia, barras na Semana e no Mês) e Ajustes > Estação com o detector.
- ESP-NOW: a mensagem de vento já leva ao Ninho o raio mais perto e quantos raios desde a última.
- Monitor serial: `raio 12` finge um raio a 12 km, para testar na bancada.
- Gráficos do clima de ponta a ponta no computador (um por linha).

### Corrigido (13/12/2026)
- Guia Clima: tinha só o gráfico de temperatura. Agora tem os mesmos do Sabiá, com um seletor de período só
  (Dia, Semana, Mês): chuva em barras, temperatura máxima e mínima, umidade do ar, pressão, vento e rajada,
  e luz. No computador ficam dois por linha.
- Gráfico comum (`comum/pagina/grafico.js`, base 0.2.0): `criarGraficos` para vários gráficos com o mesmo
  período, várias séries por gráfico, barras e escala automática. `criarGrafico` continua igual para o Solo.
- `/api/historico` aceita `temperatura_min` (mínima de cada 10 min ou do dia).

### Adicionado (12/12/2026)
- Cartão microSD opcional (pinos do Sabiá: CS 38, SCK 39, MISO 40, MOSI 41): com cartão, guarda 365 dias; sem
  cartão, grava na memória da placa como antes. O LoRa foi para os pinos 10, 11, 12 e 15 a 18.
- Registro do clima na memória da placa, no formato do Sabiá (um arquivo por dia + resumo), com os gráficos de
  Dia, Semana e Mês lendo dele (temperatura, umidade, pressão, luz, chuva, vento e rajada) e a planilha
  `/historico.csv`.
- Envio ao Google Drive igual ao do Sabiá (Ajustes > Nuvem), com `tools/drive`, `tools/painel`,
  `tools/painel-drive` e `docs/drive.md` copiados do Sabiá. A estação funciona sozinha, sem o Ninho.

### Mudado (12/12/2026)
- Placa trocada para ESP32-S3 (igual ao Sabiá, Ninho e Sabiá Lite), com os pinos de estação do Sabiá: SDA 21,
  SCL 9, pluviômetro 14, anemômetro 13. Ver docs/decisoes/2026-12-12-bem-te-vi-no-s3.md.
- Sensores com o código do Sabiá (`src/sensores.cpp`): acha BME280 ou BMP280 sozinho, modo forçado, filtro de
  leituras impossíveis e luz pelo VEML7700. Comando serial `i2c`.
- Anemômetro igual ao Sabiá: vento médio de 2 min e rajada de 3 s nos últimos 10 min (`JanelaVento`, com testes).
- Pluviômetro com o filtro de repique de 80 ms do Sabiá.
- Ajustes > Estação: chuva por basculada, fator do anemômetro e correção da temperatura, gravados na placa.

### Adicionado
- Estrutura do repositório no padrão do Sabiá e do João-de-Barro.
- Base comum (`comum/`): página com a mesma cara do Sabiá (barra lateral, guias embaixo, Ajustes com senha,
  modo demonstração), gráfico Dia/Semana/Mês, rede própria + Wi-Fi da casa, hora, atualizar pelo Wi-Fi e a
  mensagem de rádio de 16 bytes do ecossistema.
- Leitura do BME280, pluviômetro e anemômetro; gráfico de temperatura de 48 h; envio ao Ninho por ESP-NOW.
