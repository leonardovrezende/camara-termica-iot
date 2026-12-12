# Etapa 02: dois LM35 (redundância) + cooler 12 V de 4 fios

Parte da etapa 01, que já foi validada no hardware: LM35 lido pelo Uno e telemetria no MQTT pelo `D1` → `P16`. Esta etapa acrescenta:
- **um segundo LM35, lado a lado com o primeiro.** O controle passa a usar uma temperatura conjunta;
- **o cooler Delta QUR0812SH** (Dell P/N DW014, 12 V, 0,50 A). É um cooler de processador **de 4 fios com controle por PWM e tacômetro**, então dispensa transistor e diodo. A velocidade vem de um PWM de 25 kHz no `D10` (Timer1), e a rotação é lida no `D9`.

As placas ficam na **USB do computador**. O pino `5V` do Uno alimenta os LM35. O ESP32 **não recebe o fio de 5V**: ele se liga ao circuito só por `GND`, `P16` e `P17`. Com isso, o **CH2 da fonte fica livre e passa a dar 12 V ao cooler**.

![Montagem da etapa 02](montagem.svg)

Arquivos:
- `montagem.svg`: vista de montagem completa, gerada por `python3 montagem.py`.
- `diagram.json`: a montagem no Wokwi. O Wokwi não tem esse cooler, então um LED azul no `D10` mostra o PWM.
- `lm35.chip.json` + `lm35.chip.c`: custom chip do LM35, igual ao da etapa 01.
- `wokwi.toml`: configuração para a extensão Wokwi do VS Code.

## O cooler e o conector Dell de 5 pinos

O cooler usa o conector proprietário da Dell, com 5 posições e 4 fios. A pinagem é a do padrão Dell e confere com as cores do cabo:

| Pino | Fio | Função | Liga em |
|---|---|---|---|
| 1 | amarelo | Tacômetro: saída de coletor aberto, 2 pulsos por volta | `1 kΩ` → Uno **`D9`** (pull-up interno do ATmega) |
| 2 | vermelho | +12 V do motor | trilho `+` de **cima** (CH2, 12 V) |
| 3 | preto | GND | trilho `−` (GND comum) |
| 4 | azul | Entrada de PWM (lógica até 5 V, 25 kHz) | `2 × 100 Ω` (200 Ω) → Uno **`D10`** |
| 5 | — | Chave mecânica, sem contato | nada |

O conector é fêmea: use **jumpers macho** encaixados nos pinos 1 a 4. Os resistores em série protegem o Uno. No azul o valor é **200 Ω**, feito com dois de **100 Ω** em série (marrom, preto, marrom; o ponto do meio fica na coluna 26), e não 1 kΩ, porque o cooler tem um pull-up interno de ~2,9 kΩ para 5,6 V, medido com o voltímetro do Uno. Com 1 kΩ, o nível baixo no azul ficaria em 1,43 V, acima dos 0,8 V do padrão de 4 fios. Com 200 Ω, ele fica em ~0,36 V, e a corrente que entra no `D10` durante o reset não passa de ~0,08 mA. Um único 100 Ω não serve: num curto do fio azul ao GND, o `D10` forneceria 50 mA, acima do limite de 40 mA por pino. Com 200 Ω, fica em 25 mA.

O cooler tem driver próprio, então **o PWM controla só a velocidade, sem chavear a corrente do motor**. Com 0% de PWM, coolers desse tipo podem parar ou ficar numa rotação mínima. O valor de `rpm` na telemetria mostra qual é o caso deste.

## Como o firmware junta os dois LM35

A fusão está em `firmware-atmega/src/sensor_fusion.c`, com testes em `tests/test_core.c`:

| Situação | Temperatura usada pelo PID e pela segurança | Aviso (LCD e dashboard) |
|---|---|---|
| Os dois válidos, diferença ≤ 2 °C | **média** dos dois | nenhum |
| Diferença > 2 °C por 1 s | **a maior leitura**. É o lado seguro: o cooler trabalha mais e a sobretemperatura dispara antes | `LM35 DIVERG` (sai quando a diferença cai a ≤ 1,5 °C) |
| Um fora de 5–105 °C (aberto, em curto ou saturado) | só o outro. A leitura ruim sai da conta na hora | `LM35 1 FALHOU` / `LM35 2 FALHOU` após 300 ms. Volta após 1 s de leituras válidas |
| Os dois fora da faixa | nenhuma: PID parado e **cooler a 100% na hora** | `FALHA LM35` (`fault=1`) |

O LM35 tem precisão de ±0,5 a ±1 °C. Por isso, até 2 °C de diferença entre dois sensores lado a lado é normal.

**Cooler parado** (`firmware-atmega/src/fan_monitor.c`): se o cooler for comandado com 30% ou mais e o tacômetro marcar menos de 300 rpm por 3 s, aparece o aviso `COOLER PARADO`. A causa pode ser hélice travada, falta dos 12 V ou fio amarelo solto. O aviso some assim que o cooler volta a girar. Ele é só um aviso: como a lâmpada não desliga, a proteção final continua sendo a sobretemperatura de 75 °C.

Telemetria (18 campos):

`T,temp,sp,err,P,I,D,cooler,door,kp,ki,kd,sim,fault,t1,t2,warn,rpm*CS`
- `temp` é a temperatura conjunta;
- `t1` e `t2` são as leituras de cada sensor;
- `warn` é um conjunto de bits: `1` = LM35 1 falhou, `2` = LM35 2 falhou, `4` = leituras divergentes, `8` = cooler parado;
- `rpm` é a rotação medida. No modo SIM, ela é estimada a partir do comando.

## Alimentação

| Origem | Ajuste | Alimenta |
|---|---|---|
| USB do computador → Uno | — | ATmega. O pino `5V` vai ao **trilho + de baixo**, que alimenta os dois LM35 (~120 µA) |
| USB do computador → ESP32 | — | ESP32. **O pino `5V` dele fica desligado** |
| **CH2** | **12,0 V**, limite **~0,8 A** | **Trilho + de cima**: só o fio vermelho do cooler. O cooler é de 0,50 A nominal; a folga cobre o pico de partida |
| **CH1** | 30,7 V | Só a lâmpada. **Sem GND comum** com nada |

**Atenção: agora há duas tensões na mesma protoboard.**
- **Antes de ligar o CH2:** ajuste os 12,0 V no visor da fonte com a saída desligada. Depois, confira qual trilho é qual com o voltímetro do Uno (passo 5): o trilho + de baixo deve dar ~5 V (OK), e o de cima, `PERIGO` (12 V).
- **Os dois trilhos `+` nunca podem se encostar.** 12 V no 5V queimam o Uno e os LM35.

Os **GNDs são todos comuns**: CH2 `−`, trilho `−` de cima, trilho `−` de baixo, Uno, ESP32 e o preto do cooler. O PWM e o tacômetro têm o GND como referência.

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

Metade de baixo (linhas `f`–`j`), com o cooler:

| Coluna | Linha | Ligação |
|---|---|---|
| 24 | h / j | 1º 100 Ω do PWM (perna 1) / fio ← Uno **`D10`** |
| 25 | f / j | 1 kΩ do tacômetro (perna 1) / fio → Uno **`D9`** |
| 26 | h / i | 1º 100 Ω do PWM (perna 2) / 2º 100 Ω do PWM (perna 1) |
| 27 | f / j | 1 kΩ do tacômetro (perna 2) / cooler pino 1, **amarelo** |
| 28 | g / j | Jumper ← trilho `+` de **cima** (12 V), passando pela coluna 28 livre da metade de cima / cooler pino 2, **vermelho** |
| 30 | i / j | 2º 100 Ω do PWM (perna 2) / cooler pino 4, **azul** |

Trilhos:

| Trilho | Ligação |
|---|---|
| `+` de cima | CH2 `+` (12 V) e jumper → coluna 28 |
| `−` de cima | CH2 `−`, ESP32 `GND` (o de cima, ao lado do `P23`) e jumper → trilho `−` de baixo (GND comum) |
| `+` de baixo | Uno `5V` |
| `−` de baixo | Uno `GND` e cooler pino 3, **preto** |

O resistor do PWM vai da coluna 24 à 30 na linha `h`, passando por cima das colunas 25 a 29 sem se encaixar nelas: dobre as pernas no tamanho certo.

## Teste físico passo a passo

**1. Firmware.** Desconecte o fio azul da UART (`P17` → `D0`) e grave os dois:
```
make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM1
arduino-cli compile --upload --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 firmware-esp32/camara_esp32
```
Depois religue o fio da UART. O Wi-Fi já está gravado na NVS do ESP32.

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

**5. Cooler sozinho, antes de ligar ao Uno (sem multímetro: o Uno vira voltímetro).**
1. Com o CH2 em 12,0 V / 0,8 A, ligue **só o vermelho (12 V) e o preto (GND)**. Sem sinal no azul, o cooler deve girar no máximo, e o visor da fonte deve mostrar até ~0,5 A.
2. Grave o voltímetro no Uno, com o fio da UART no `D0` desconectado:
   ```
   make -C firmware-atmega flash-diag PORT=/dev/ttyACM1
   ```
3. Monte o divisor na metade de **baixo**, conforme o esquemático [`teste-voltimetro/`](teste-voltimetro/README.md) ([montagem.svg](teste-voltimetro/montagem.svg)):
   - um 100 kΩ da coluna 16 à 19 (linha `g`);
   - outro 100 kΩ da coluna 19 à 22 (linha `h`);
   - a coluna 22 (linha `j`) → trilho `−` de baixo;
   - a coluna 19 (linha `j`) → Uno **`A3`**.

   Essas colunas continuam livres na montagem completa, então os LM35 e o divisor da UART podem ficar onde estão. Se não tiver outros dois de 100 kΩ, use por um momento os dois pull-downs dos LM35.
4. Abra a leitura, com a ponte e o Arduino IDE fechados:
   ```
   arduino-cli monitor -p /dev/ttyACM1 -c baudrate=38400
   ```
   Com a coluna 16 solta, deve aparecer `fio = 0,00 V ... OK`.
5. Encoste o fio a medir na coluna 16 (linha `f`), um de cada vez: primeiro o **azul**, depois o **amarelo**.
   - `OK` (≤ 5,5 V): pode ligar ao Uno. Espera-se cerca de 3,3 a 5 V no azul, e de 0 V a poucos volts no amarelo.
   - `DUVIDOSO` ou `PERIGO`: **não ligue** e me avise.

   O mesmo teste confirma os trilhos: o `+` de baixo dá ~5 V, e o `+` de cima dá `PERIGO`, porque está em 12 V.
6. Desmonte o divisor e regrave o firmware principal (`make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM1`).

O divisor 100k/100k mantém o Uno seguro durante a medição: mesmo com 12 V no fio, o `A3` vê 6 V através de 100 kΩ, uma corrente desprezível para o diodo de proteção do pino.

**6. Cooler pelo Uno.** Ligue o amarelo (coluna 27) e o azul (coluna 30).
- **Liga:** ponha o setpoint em **20 °C** e clique em "Aplicar". O cooler deve acelerar perto do máximo, e o cartão "Cooler 12 V" mostra a rotação. Espere alguns milhares de rpm.
- **Desliga:** volte o setpoint para **30 °C**. O comando cai a 0% e o cooler desacelera; ele pode parar ou ficar numa rotação mínima.

**7. Aviso de cooler parado.** Com o cooler comandado acima de 30%, segure a hélice com cuidado (ela é forte) ou solte o fio amarelo. Em ~3 s aparecem o aviso vermelho "Cooler parado" e o selo `Cooler: PARADO`. Solte a hélice: o aviso some.

**Teste sem hardware (modo SIM).** No dashboard, ligue "Modo Simulação" e depois "Divergência LM35 2". Isso envia `SET,SKEW,3` e soma +3 °C ao LM35 2 simulado.

## Simulação no Wokwi

As limitações são as mesmas da etapa 01 (sem capacitor, só a primeira placa simula, e a fonte aparece como nota de texto). Além disso:
- **O cooler não existe no Wokwi.** O LED azul ligado ao `D10` pelo 200 Ω acende com o brilho proporcional ao PWM.
- **Não há tacômetro na simulação.** Com o cooler acima de 30%, o aviso `COOLER PARADO` aparece após 3 s, como esperado.
- Há dois custom chips `chip-lm35` (`lm35a` e `lm35b`). Durante a simulação, clique em cada um para ajustar a temperatura. Uma diferença maior que 2 °C provoca o aviso.

Os passos para montar no wokwi.com ou no VS Code são os mesmos do [README da etapa 01](../01-medicao-temperatura/README.md#simulação-no-wokwi).
