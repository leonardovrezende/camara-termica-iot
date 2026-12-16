# Montagem Física na Bancada (1 protoboard · 3 jumpers internos)

O gerador [`montagem.py`](montagem.py) gera **2 guias independentes** para **uma única protoboard de 840 pontos**, **6 resistores** e **3 jumpers internos na protoboard** (sem ponte `W`):

| Guia | Quando usar |
|---|---|
| **[`pet-delta.svg`](pet-delta.svg)** | **Bancada no PET** (fonte Multi-output do PET, sem lâmpada) + **Cooler Delta 80 mm** (Dell 5 pinos) + **Servo MG996R** |
| **[`lab-completo.svg`](lab-completo.svg)** | **Laboratório / maquete completa** (`3× Keithley 2231A-30-3` + lâmpada halógena isolada) + **Cooler Delta 80 mm** + **Servo MG996R** |

O **esquemático elétrico oficial (KiCad 10, `ERC = 0 erros / 0 avisos`)** e a lista de materiais ficam em [`../kicad/esquematico.svg`](../kicad/esquematico.svg) ([PDF](../kicad/esquematico.pdf) · [BOM](../kicad/bom.csv)).

## Regras críticas (valem nos 2 guias)

1. **Potência direta nos atuadores:** `+12 V` / `GND` do cooler e `+6,0 V` / `GND` do servo **MG996R** saem direto da fonte para eles, **sem passar pela protoboard** (trilho superior e inferior esquerdo ficam vazios).
2. **Estrela de GND obrigatória:** una os **3 bornes PRETOS `−`** na própria fonte (`SLAVE −` ↔ `MASTER −` ↔ `5V/3A −` no PET; `CH1 −` ↔ `CH2 −` ↔ `CH3 −` na Keithley 1). Na fonte do PET, **nunca use os 2 bornes amarelos `GND`** (são terra de chassi da tomada). O `GND` do LM35 (`col. 36`) continua dedicado ao **2º pino `GND` do Uno**.
3. **Proteção USB:** desligue/desconecte os `5 V` da fonte antes de plugar cabo USB no Uno ou no ESP32.
4. **Zero ponte `W` e mínimo de jumpers:** os sinais do cooler (`col. 6..19`) e do servo (`col. 23..26`) ficam à esquerda sem tocar nos trilhos; tudo que usa `+5 V` / `GND` (`LM35`, divisor UART `1 kΩ / 2,2 kΩ` e `ESP32` em `col. 41..59`) usa apenas o **trilho inferior direito (`32..60`)**. `Uno D0` vai direto ao `P17` (`col. 51a`), `2,2 kΩ` cai direto no trilho `GND` (`col. 39`) e restam apenas 3 jumpers internos (`ESP32 5V`, `ESP32 GND` e `3,3 V -> P16`).

## Pinagem do cooler Delta 80 mm (Dell 5 pinos)

| Pino | Cor | Destino |
|---|---|---|
| Pino `1` | Amarelo | `1 kΩ` -> Uno `D9` (tacômetro) |
| Pino `2` | Vermelho | `+12 V` direto da fonte (`12 V +`) |
| Pino `3` | Preto | `GND` direto da fonte (`12 V −`) |
| Pino `4` | Azul | `2×100 Ω` -> Uno `D10` (PWM `25 kHz`) |
| Pino `5` | Vazio | Chave mecânica do conector |
