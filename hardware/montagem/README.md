# Montagem Física na Bancada (1 protoboard · 3 guias limpos)

Em vez de misturar bancada do PET, laboratório e dois modelos de cooler num único desenho carregado, o gerador [`montagem.py`](montagem.py) gera **3 guias independentes** para **uma única protoboard de 840 pontos** e **6 resistores no circuito inteiro**, com potência direta nos atuadores (**`12 V` do cooler e `6 V` do servo MG996R vão direto da fonte**, deixando o **trilho superior 100% livre**):

| Guia | Quando usar |
|---|---|
| **[`pet-delta.svg`](pet-delta.svg)** | **Bancada no PET** (só a fonte Multi-output do PET, sem lâmpada) + **Cooler Delta 80 mm** (Dell 5 pinos) + **Servo MG996R** |
| **[`pet-foxconn.svg`](pet-foxconn.svg)** | **Bancada no PET** (só a fonte Multi-output do PET, sem lâmpada) + **Cooler Foxconn 92 mm** (Intel 4 pinos) + **Servo MG996R** |
| **[`lab-completo.svg`](lab-completo.svg)** | **Laboratório / maquete completa** (`3× Keithley 2231A-30-3` + lâmpada halógena isolada) + **Cooler Delta 80 mm** + **Servo MG996R** |

O **esquemático elétrico oficial (KiCad 10, `ERC = 0 erros / 0 avisos`)** e a lista de materiais ficam em [`../kicad/esquematico.svg`](../kicad/esquematico.svg) ([PDF](../kicad/esquematico.pdf) · [BOM](../kicad/bom.csv)).

## Regras críticas (valem nos 3 guias)

1. **Potência direta nos atuadores:** `+12 V` / `GND` do cooler e `+6,0 V` / `GND` do servo **MG996R** saem direto da fonte para eles, **sem passar pela protoboard** (trilho superior fica vazio).
2. **Estrela de GND obrigatória:** una os **3 bornes PRETOS `−`** na própria fonte (`SLAVE −` ↔ `MASTER −` ↔ `5V/3A −` no PET; `CH1 −` ↔ `CH2 −` ↔ `CH3 −` na Keithley 1). Na fonte do PET, **nunca use os 2 bornes amarelos `GND`** (são terra de chassi da tomada). O `GND` do LM35 continua dedicado ao **2º pino `GND` do Uno**.
3. **Proteção USB:** desligue/desconecte os `5 V` da fonte antes de plugar cabo USB no Uno ou no ESP32.
4. **Serigrafia real (64 col. físicas):** a marcação `1` começa na 3ª coluna física. Feche a ponte `W` (`29 → 32`) **apenas no trilho inferior** (`+5 V` e `GND`).

## Diferença dos 4 fios entre os dois coolers (todo o resto é idêntico)

| Destino | **Delta 80 mm** (Dell 5 pinos) | **Foxconn 92 mm** (Intel 4 pinos) |
|---|---|---|
| **`GND` direto da fonte (`12 V −`)** | Pino `3` (preto) | Pino `1` (preto) |
| **`+12 V` direto da fonte (`12 V +`)** | Pino `2` (vermelho) | Pino `2` (amarelo) |
| **`1 kΩ` -> Uno `D9` (tacômetro)** | Pino `1` (amarelo) | Pino `3` (verde) |
| **`2×100 Ω` -> Uno `D10` (PWM `25 kHz`)** | Pino `4` (azul) | Pino `4` (azul) |
| **Chave mecânica** | Pino `5` (vazio) | *(não tem)* |
