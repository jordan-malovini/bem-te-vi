# Hardware do Bem-te-vi

A estação do Sabiá, separada. As peças de clima, a fiação e os pinos são **os mesmos do Sabiá** (`sabia/docs/hardware.md`), para usar o mesmo estoque e o mesmo firmware de leitura. A diferença está no que vem a mais: o detector de raios, a biruta, o rádio LoRa e a energia solar.

As peças estão por **função**. Onde o modelo ainda não foi escolhido, a tabela diz o tipo de ligação, que é o que decide os pinos.

## Peças

| Função | Peça | Ligação | Precisa? |
| --- | --- | --- | --- |
| Placa | ESP32-S3 N16R8 (a mesma do Sabiá, do Ninho e do Sabiá Lite) | – | Sim |
| Temperatura, umidade e pressão | BME280 (ou BMP280, sem umidade), módulo HW-611 | I²C | Sim |
| Luz | VEML7700 | I²C | Sim |
| Chuva | Pluviômetro basculante com reed (impresso em 3D) | Entrada com interrupção | Sim |
| Vento (velocidade) | Anemômetro de conchas com reed | Entrada com interrupção | Sim |
| Vento (direção) | Biruta com resistores (modelo a escolher) | Entrada analógica (ADC1) | Opcional |
| Raios | AS3935 | I²C + 1 pino de aviso (IRQ) | Opcional |
| Hora sem internet | RTC DS3231 | I²C | Recomendado com solar |
| Registro longo | Cartão microSD | SPI próprio (HSPI) | Opcional |
| Rádio | Módulo LoRa SX1262, 915 MHz, com antena | SPI (FSPI) + 3 pinos | Opcional |
| Energia | Fonte 5 V **ou** o conjunto solar (abaixo) | – | Sim |
| Caixa, abrigo de pratos, suportes | Impressos em 3D (PETG ou ASA) | – | Sim |

## Mapa de pinos (ESP32-S3)

| GPIO | Ligado em | Observação |
| --- | --- | --- |
| 21 | SDA do I²C | BME280, VEML7700, AS3935 e RTC no mesmo par de fios |
| 9 | SCL do I²C | |
| 14 | Pluviômetro (reed ao GND) | Igual ao Sabiá |
| 13 | Anemômetro (reed ao GND) | Igual ao Sabiá |
| 4 | Biruta | ADC1 (funciona com o Wi-Fi ligado) |
| 5 | IRQ do AS3935 | Sobe a cada raio; sem o fio, o firmware lê o chip a cada 0,5 s |
| 6 | Tensão da bateria | ADC1, pelo divisor (só com energia solar) |
| 7 | Tensão do painel solar | ADC1, pelo divisor (só com energia solar) |
| 38, 39, 40, 41 | Cartão SD: CS, SCK, MISO, MOSI | Igual ao Sabiá (HSPI) |
| 12, 11, 15, 10 | LoRa: SCK, MOSI, MISO, CS | FSPI, barramento só do rádio |
| 17, 18, 16 | LoRa: DIO1, BUSY, RESET | |
| 48 | LED RGB da própria placa | |
| 1, 2, 42, 47 | Livres | Para o que vier depois |

Os pinos do LoRa são o padrão do firmware. Dá para trocar em **Ajustes › Rádio LoRa**, sem recompilar.

### Pinos evitados (os mesmos do Sabiá)

| GPIO | Motivo |
| --- | --- |
| 0, 3, 45, 46 | Pinos de boot (strapping) |
| 8 | Não lê na placa da Rev A (teste de pinos do Sabiá) |
| 19, 20 | USB nativo |
| 26 a 32 | Memória flash |
| 33 a 37 | PSRAM octal (placa N16R8) |
| 43, 44 | Serial (UART0) |

### Endereços no I²C

| Peça | Endereço |
| --- | --- |
| BME280 / BMP280 | 0x76 (SDO no GND) ou 0x77 (SDO no 3,3 V) |
| VEML7700 | 0x10 |
| AS3935 | 0x03 com A0 e A1 em 3,3 V (o firmware procura também 0x02 e 0x01). SI em 3,3 V escolhe o I²C |
| RTC DS3231 | 0x68 (e 0x57, a memória da mesma placa) |

## Energia solar e bateria

Na tomada, basta uma fonte de 5 V e 2 A. Longe da tomada, entra o conjunto solar.

### A conta

O Bem-te-vi fica sempre ligado (Wi-Fi da página, rádio ouvindo, sensores a cada 5 s):

| Item | Valor |
| --- | --- |
| Consumo médio | cerca de 0,5 W (ESP32-S3 com Wi-Fi ~0,4 W, mais sensores e rádio ouvindo) |
| Por dia | 0,5 W × 24 h = 12 Wh |
| Para 3 dias sem sol | 12 Wh × 3 = 36 Wh de bateria |
| Bateria de lítio 1S (3,7 V) | 36 Wh ÷ 3,7 V ≈ 10 Ah, por exemplo 4 células 18650 de 3 000 mAh em paralelo (12 Ah, 44 Wh) |
| Painel | 12 Wh ÷ 4 h de sol útil ÷ 0,7 de perdas ≈ 4,3 W, então **6 V e 10 W** dá folga para os dias nublados |

São números de partida: medir o consumo real na bancada e refazer a conta.

### Peças do conjunto solar

| Função | Peça | Observação |
| --- | --- | --- |
| Painel | 6 V, 10 W | Voltado para o norte, inclinado mais ou menos a latitude do lugar |
| Carregador | CN3791 (MPPT para 1 célula de lítio) | Aproveita melhor o painel que um TP4056 |
| Bateria | 4 × 18650 em paralelo, com BMS 1S | Células iguais e do mesmo lote |
| Regulador | Buck-boost de 3,3 V (ex.: TPS63020) | Liga no 3V3 da placa: aproveita a bateria até o fim |
| Medida da bateria | Divisor de 100 kΩ + 100 kΩ, com 100 nF no pino | No GPIO 6 |
| Medida do painel | Divisor de 200 kΩ + 100 kΩ, com 100 nF no pino | No GPIO 7 (6 V do painel viram ~2 V no pino) |
| Proteção | Fusível de 3 A na saída da bateria | |

### O que o firmware ainda precisa ganhar

- Ler a bateria e o painel e mostrar na página.
- Com a bateria baixa, medir com menos frequência e desligar o Wi-Fi da página fora das janelas, como o João-de-Barro faz.

O rádio LoRa continua mandando o resumo de 5 min: é o que mais importa para o Sabiá Lite.

## Ligações

A ligação de cada peça de clima (RTC, BME280, VEML7700, SD, pluviômetro) está em `sabia/docs/hardware.md`, com os mesmos pinos. Nos **reeds** (chuva e vento), use pull-up de 10 kΩ, capacitor de 100 nF e resistor de 1 kΩ em série, e cabo trançado de até 3 m.
