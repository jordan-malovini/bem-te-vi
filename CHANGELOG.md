# Changelog

## [0.1] - em desenvolvimento

### Mudado (12/12/2026)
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
