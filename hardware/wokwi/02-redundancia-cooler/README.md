# Etapa 02: dois LM35 (redundância) + cooler 12 V com TIP122

Parte da etapa 01, que já foi validada no hardware: LM35 lido pelo Uno e telemetria no MQTT pelo `D1` → `P16`. Esta etapa acrescenta:
- **um segundo LM35, lado a lado com o primeiro.** O controle passa a usar uma temperatura conjunta;
- **o cooler de 12 V**, acionado pelo `D11` (PWM do Timer2) por meio de um TIP122.

As placas ficam na **USB do computador**. O pino `5V` do Uno alimenta os LM35. O ESP32 **não recebe o fio de 5V**: ele se liga ao circuito só por `GND`, `P16` e `P17`. Com isso, o **CH2 da fonte fica livre e passa a dar 12 V ao cooler**.

![Montagem da etapa 02](montagem.svg)

Arquivos:
- `montagem.svg`: vista de montagem completa, gerada por `python3 montagem.py`.
- `diagram.json`: a montagem no Wokwi. O Wokwi não tem TIP122, 1N4007 nem cooler, então um LED azul no `D11` mostra o PWM.
- `lm35.chip.json` + `lm35.chip.c`: custom chip do LM35, igual ao da etapa 01.
- `wokwi.toml`: configuração para a extensão Wokwi do VS Code.

## Como o firmware junta os dois LM35

A fusão está em `firmware-atmega/src/sensor_fusion.c`, com testes em `tests/test_core.c`:

| Situação | Temperatura usada pelo PID e pela segurança | Aviso (LCD e dashboard) |
|---|---|---|
| Os dois válidos, diferença ≤ 2 °C | **média** dos dois | nenhum |
| Diferença > 2 °C por 1 s | **a maior leitura**. É o lado seguro: o cooler trabalha mais e a sobretemperatura dispara antes | `LM35 DIVERG` (sai quando a diferença cai a ≤ 1,5 °C) |
| Um fora de 5–105 °C (aberto, em curto ou saturado) | só o outro. A leitura ruim sai da conta na hora | `LM35 1 FALHOU` / `LM35 2 FALHOU` após 300 ms. Volta após 1 s de leituras válidas |
| Os dois fora da faixa | nenhuma: PID parado e **cooler a 100% na hora** | `FALHA LM35` (`fault=1`) |

O LM35 tem precisão de ±0,5 a ±1 °C. Por isso, até 2 °C de diferença entre dois sensores lado a lado é normal.

Telemetria (17 campos):

`T,temp,sp,err,P,I,D,cooler,door,kp,ki,kd,sim,fault,t1,t2,sens*CS`
- `temp` é a temperatura conjunta;
- `t1` e `t2` são as leituras de cada sensor;
- `sens` é um conjunto de bits: `1` = LM35 1 falhou, `2` = LM35 2 falhou, `4` = leituras divergentes.

## Alimentação

| Origem | Ajuste | Alimenta |
|---|---|---|
| USB do computador → Uno | — | ATmega. O pino `5V` vai ao **trilho + de baixo**, que alimenta os dois LM35 (~120 µA) |
| USB do computador → ESP32 | — | ESP32. **O pino `5V` dele fica desligado** |
| **CH2** | **12,0 V**, limite **~0,5 A** | **Trilho + de cima**: só o cooler e o 1N4007 |
| **CH1** | 30,7 V | Só a lâmpada. **Sem GND comum** com nada |

**Atenção: agora há duas tensões na mesma protoboard.**
- **Antes de ligar o CH2:** ajuste os 12,0 V com a saída desligada, ligue e meça os **12 V no trilho + de cima** e os **5 V no trilho + de baixo** (este com o Uno na USB).
- **Os dois trilhos `+` nunca podem se encostar.** 12 V no 5V queimam o Uno e os LM35.

Os **GNDs são todos comuns**: CH2 `−`, trilho `−` de cima, trilho `−` de baixo, Uno e ESP32. O emissor do TIP122 precisa voltar ao mesmo GND do `D11`.

## Ligações na protoboard

Metade de cima (linhas `a`–`e`):

| Coluna | Linha | Ligação |
|---|---|---|
| 2 | a | LM35 1 `+Vs` (pino da esquerda, com a face plana para frente) |
| 2 | b | 100 nF do LM35 1 (perna 1) |
| 2 | e | Jumper → trilho `+` de **baixo** (5 V) |
| 4 | a | LM35 1 `Vout` (pino do meio) |
| 4 | d | 100 kΩ do LM35 1 (perna 1) |
| 4 | e | Fio → Uno **`A0`** |
| 6 | a | LM35 1 `GND` (pino da direita) |
| 6 | b | 100 nF do LM35 1 (perna 2) |
| 6 | d | 100 kΩ do LM35 1 (perna 2) |
| 6 | e | Jumper → trilho `−` de baixo |
| 8 | a / b / e | LM35 2 `+Vs` / 100 nF / jumper → trilho `+` de baixo |
| 10 | a / d / e | LM35 2 `Vout` / 100 kΩ / fio → Uno **`A2`** |
| 12 | a / b / d / e | LM35 2 `GND` / 100 nF / 100 kΩ / jumper → trilho `−` de baixo |
| 15 | c / e | 1 kΩ do divisor (perna 1) / fio ← Uno `D1` (TX) |
| 18 | a / c / d | Fio → ESP32 **`P16`** / 1 kΩ (perna 2) / 2 kΩ (perna 1) |
| 21 | d / e | 2 kΩ (perna 2) / jumper → trilho `−` de baixo |
| 23 | a / e | Fio ← ESP32 **`P17`** / fio → Uno `D0`. **Desconectar ao gravar o Uno** |

Metade de baixo (linhas `f`–`j`), com o circuito do cooler:

| Coluna | Linha | Ligação |
|---|---|---|
| 24 | h / j | 1 kΩ da base (perna 1) / fio ← Uno **`D11`** |
| 27 | f / h | TIP122 **B** (base) / 1 kΩ da base (perna 2) |
| 28 | f / i / j | TIP122 **C** (coletor) / 1N4007 **ânodo** / fio → cooler **`−`** (preto) |
| 29 | f / j | TIP122 **E** (emissor) / jumper → trilho `−` de baixo |
| 30 | f / i / j | Jumper ← trilho `+` de **cima** (12 V) / 1N4007 **cátodo (faixa)** / fio → cooler **`+`** (vermelho) |

Trilhos:

| Trilho | Ligação |
|---|---|
| `+` de cima | CH2 `+` (12 V) e jumper → coluna 30 |
| `−` de cima | CH2 `−` e jumper → trilho `−` de baixo (GND comum) |
| `+` de baixo | Uno `5V` |
| `−` de baixo | Uno `GND`, ESP32 `GND` (o do lado direito, entre `P12` e `P13`), emissor do TIP122 |

Detalhes das peças:
- **TIP122 de frente** (lado do texto visível, aba metálica atrás): **B, C, E** da esquerda para a direita. A aba metálica é ligada ao coletor, então não a encoste em outros fios.
- **1N4007 (diodo de roda livre):** a faixa (cátodo) vai no +12 V. Ele absorve o pico de tensão do motor do cooler a cada desligamento do PWM. **Se ficar invertido, ele curto-circuita o CH2 assim que o TIP122 conduz:** o limite de 0,5 A da fonte protege, mas confira antes de ligar.
- **1 kΩ na base:** com 5 V no `D11`, passa ~3,6 mA de base. Como o TIP122 é Darlington (ganho ≥ 1000), isso basta para coolers de até alguns ampères.
- **Dois 100 kΩ (pull-down nos dois `Vout`):** um LM35 desconectado lê 0 V e é declarado falho, em vez de flutuar com um valor plausível.

## Teste físico passo a passo

**1. Firmware.** Desconecte o fio azul do `D0` e grave os dois:
```
make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM1
arduino-cli compile --upload --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 firmware-esp32/camara_esp32
```
Depois religue o fio azul. O Wi-Fi já está gravado na NVS do ESP32.

**2. Os dois LM35, ainda com o CH2 desligado.** Abra o dashboard. A temperatura conjunta deve aparecer no cartão principal, e os valores de LM35 1, LM35 2 e Δ logo abaixo. O gráfico "Redundância: LM35 1 × LM35 2" mostra as três curvas e o Δ. Lado a lado, o Δ deve ficar abaixo de ~1 °C. No LCD, a 2ª tela mostra `1:xx.x 2:xx.x` e a diferença.

**3. Aviso de divergência.** Segure **só o LM35 2** entre os dedos. Quando o Δ passar de 2 °C:
- em ~1 s aparece o aviso amarelo "Leituras discrepantes" e o selo `LM35 1/2: DIVERGENTES`;
- a temperatura conjunta passa a ser a do LM35 2, que está mais quente.

Solte o sensor: o aviso some quando o Δ cai abaixo de 1,5 °C.

**4. Falha de um sensor.** Solte o fio do `Vout` do LM35 2 (coluna 10, linha e). Em ~0,3 s:
- aparece o aviso `LM35 2 falhou`;
- o controle segue só com o LM35 1;
- o selo "Segurança" continua `OK`.

Reconecte o fio. Depois, solte os dois `Vout`: a segurança acusa `FALHA LM35` e o cooler é comandado a 100%.

**5. Cooler.** Ligue o CH2, já medido em 12,0 V:
- **Liga:** no dashboard, ponha o setpoint em **20 °C**, abaixo da temperatura ambiente, e clique em "Aplicar". O erro fica positivo e o cooler deve girar perto de 100%.
- **Desliga:** volte o setpoint para **30 °C**. O erro fica negativo e o cooler para.

No CH2, a corrente deve ficar na faixa nominal do cooler (em geral 0,1–0,3 A). Se a fonte entrar em limite de corrente, desligue e confira o 1N4007 e o TIP122.

**Teste sem hardware (modo SIM).** No dashboard, ligue "Modo Simulação" e depois "Divergência LM35 2". Isso envia `SET,SKEW,3` e soma +3 °C ao LM35 2 simulado.

## Simulação no Wokwi

As limitações são as mesmas da etapa 01 (sem capacitor, só a primeira placa simula, e a fonte aparece como nota de texto). Além disso:
- **Não há TIP122, 1N4007 nem cooler no Wokwi.** O LED azul ligado ao `D11` pelo 1 kΩ acende com o brilho proporcional ao PWM.
- Há dois custom chips `chip-lm35` (`lm35a` e `lm35b`). Durante a simulação, clique em cada um para ajustar a temperatura. Uma diferença maior que 2 °C provoca o aviso.

Os passos para montar no wokwi.com ou no VS Code são os mesmos do [README da etapa 01](../01-medicao-temperatura/README.md#simulação-no-wokwi).
