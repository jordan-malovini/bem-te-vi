# Firmware do Bem-te-vi

PlatformIO (extensão do VS Code). Abra a pasta `firmware/` no VS Code.

| Tarefa | Comando |
| --- | --- |
| Compilar | `pio run -e esp32s3` |
| Gravar na placa | `pio run -e esp32s3 -t upload` |
| Testes da lógica no computador | `pio test -e native` |
| Monitor serial | `pio device monitor` |

**Gravar sem compilar:** cada compilação na `main` publica em **Releases** ("Firmware mais recente") o
`bem-te-vi-esp32s3-completo.bin` (gravar no endereço 0x0 pelo <https://espressif.github.io/esptool-js/>) e o
`bem-te-vi-esp32s3-app.bin` (para atualizar pelo Wi-Fi em Ajustes > Sistema). O completo apaga os ajustes e o registro
da memória da placa (o do cartão SD continua).

**Primeira vez:** o módulo liga a rede própria **BemTeVi-Bem-te-vi** (senha `bemtevi1234`). Conecte o celular e abra
`http://192.168.4.1`. Em Ajustes > Rede, informe o Wi-Fi da casa; depois a página abre em `http://bemtevi.local`.
Senha da página de fábrica: `bemtevi1234`.

**Ver a página sem placa:** abra `data/index.html` direto no navegador (modo demonstração, qualquer senha).

## Pastas

| Pasta | Conteúdo |
| --- | --- |
| `pagina/` | `modulo.json` (nome, guias, grupos de Ajustes) e as partes da página que só este módulo tem |
| `data/index.html` | Página montada (não edite: é gerada por `../comum/firmware/montar_pagina.py` a cada compilação) |
| `src/main.cpp` | O que é só deste módulo; a rede e a página vêm de `../comum/firmware/ComumRede` |
| `lib/` | Lógica testável no computador |
| `test/` | Testes (`test_comum` testa a parte comum) |
| `include/pinos.h` | Pinos |

**Placa:** ESP32-S3 N16R8 (DevKitC-1, 16 MB), igual ao Sabiá, ao Ninho e ao Sabiá Lite. Placa gravada com a versão
antiga (4 MB) continua recebendo atualização pelo Wi-Fi; para usar os 16 MB, grave o completo uma vez. BME280 no I2C (SDA 21, SCL 9), pluviômetro no GPIO 14, anemômetro no GPIO 13 (os mesmos pinos do Sabiá), ambos ao GND. Ainda não testado na placa.
