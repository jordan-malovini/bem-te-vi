# BEM-TE-VI

**Estação meteorológica do ecossistema**

Módulo separado que mede o tempo no local (temperatura, umidade, pressão, luz, vento, chuva e raio) e manda os dados para a central [NINHO](https://github.com/jordan-malovini/ninho).

Autor: Jordan · Projeto futuro (só ideia, nada comprado) · Dezembro de 2026

---

## O que é

Hoje a estação meteorológica fica dentro do [Sabiá](https://github.com/jordan-malovini/sabia) (o Sabiá Completo). Isso tem dois problemas:

- **Ocupa muitos pinos** do Sabiá, que também precisa de pinos para os relés.
- **Mede errado dentro da caixa:** em 11/12/2026 a caixa chegou a 38,3 °C, abafada, e a umidade e a temperatura lidas ali não são as do tempo lá fora.

O BEM-TE-VI tira a estação de dentro do controlador e coloca num poste próprio, no lugar certo para medir. Com ele, o [Sabiá Lite](https://github.com/jordan-malovini/sabia-lite) fica só com relés e tela.

## Papel no ecossistema

- Mede o tempo e manda ao NINHO pelo rádio LoRa (915 MHz).
- O NINHO guarda, mostra na página única e repassa ao Sabiá Lite o que ele precisa para o balanço hídrico (chuva e temperatura).
- É um **upgrade opcional:** quem tem só o Sabiá Lite pode colocar o BEM-TE-VI depois.

## O que medir

| Medida | Sensor (ideia inicial) | Observação |
| --- | --- | --- |
| Temperatura, umidade e pressão | BME280 (o mesmo do Sabiá) | Dentro de um abrigo ventilado (abrigo de pratos impresso em 3D), longe do sol direto |
| Luz | VEML7700 (o mesmo do Sabiá) | Em cima, sem sombra |
| Chuva | Pluviômetro basculante impresso em 3D (o mesmo do Sabiá) | Reed switch, 0,2 mm por basculada |
| Vento (velocidade) | Anemômetro de conchas com reed | O firmware do Sabiá já conta no GPIO 13 |
| Vento (direção) | Biruta com resistores ou sensor magnético **(a pesquisar)** | Uma entrada analógica |
| Raio | AS3935 (detector de raios, I2C ou SPI) | Avisa raio a até ~40 km e a distância aproximada **(a confirmar)** |

## Ideia inicial de hardware

| Peça | Observação |
| --- | --- |
| ESP32-S3 | A mesma placa do Sabiá, do Ninho e do Sabiá Lite (estoque de um modelo só) |
| Módulo LoRa 915 MHz | SPI, igual ao do NINHO |
| Energia | Placa solar e bateria 18650, como no João-de-Barro, ou fonte se tiver tomada perto |
| Abrigo e suportes | Impressos em 3D |

A maioria dos sensores fica no I2C (dois pinos para todos). Chuva e vento usam um pino de interrupção cada.

## A decidir

- Placa e energia (solar ou tomada).
- De quanto em quanto tempo mandar (vento e raio mudam rápido; temperatura não).
- O que o Sabiá Completo faz quando existir um BEM-TE-VI por perto.

## Estado

Firmware (12/12/2026): a leitura dos sensores veio do Sabiá, onde já funciona na placa. BME280 ou BMP280 (acha sozinho qual é), luz (VEML7700), pluviômetro e anemômetro (média de 2 min e rajada), com calibração em Ajustes > Estação. Funciona sozinha, como todo módulo: guarda o registro do clima na memória da placa (no formato do Sabiá), mostra os gráficos, baixa a planilha e envia ao Google Drive ([docs/drive.md](docs/drive.md), painel em [tools/](tools/)). Também avisa o Ninho por ESP-NOW. Placa: ESP32-S3, com os mesmos pinos de estação do Sabiá; ainda não testada. O LoRa já está no firmware (opcional, ainda sem o módulo para testar). Falta biruta e energia solar.

Raio (13/12/2026, **ainda não testado na placa**): o firmware já lê o AS3935 (`src/detector_raio.cpp`, IRQ no GPIO 5, endereço 0x01, 0x02 ou 0x03 achado sozinho) e grava cada raio no registro do dia (linha `D;HH:MM;km;energia`, que também vai ao Drive) e o total de cada dia em `/raios.csv`. Na página: cartão "Raio mais perto" (última meia hora, quantos na última hora, aproximando ou afastando) e o gráfico Raios: no Dia, um ponto por raio (hora × distância: pontos descendo = tempestade chegando); na Semana e no Mês, quantos raios por dia. Ajustes > Estação: ao ar livre ou não, nível de ruído, sintonia da antena e ignorar interferências. Para testar sem tempestade: no monitor serial, `raio 12` finge um raio a 12 km. O AS3935 não diz a direção, só a distância. **As peças só serão compradas depois que o João-de-Barro estiver pronto.**

## Documentação e código

| Onde | O quê |
| --- | --- |
| [firmware/](firmware/README.md) | Como compilar, gravar e abrir a página |
| [comum/](comum/README.md) | O que é igual em todos os módulos (página, rede, ajustes, mensagem de rádio) |
| [docs/decisoes/](docs/decisoes/) | Por que cada escolha foi feita |
| [CHANGELOG.md](CHANGELOG.md) | Histórico de versões |

## Estrutura do repositório

```
README.md  CHANGELOG.md
comum/     base igual em todos os módulos (a original fica no ninho)
docs/      decisões e diário
firmware/  código (src, lib, test) e página (pagina, data)
hardware/  esquemas, placa e caixa
tests/     roteiros de bancada e de campo
tools/     ferramentas (atualizar_comum.py)
assets/    logo e fotos
```

## Licença

- **Firmware, ferramentas e documentação:** MIT
- **Hardware:** CC BY-SA 4.0
