# Etapa 01: medição de temperatura (Uno + ESP32 + LM35)

Primeiro teste físico, ainda sem a maquete: confere a leitura real do LM35 pelo ATmega328P
e o caminho ATmega → ESP32 → MQTT → dashboard. Esta etapa não usa LCD, encoder, fim de curso nem cooler.
A lâmpada halógena não entra no circuito: ela fica ligada no próprio canal da fonte e não tem ligação com as placas.

![Montagem da etapa 01](montagem.svg)

Arquivos:
- `montagem.svg`: vista de montagem completa, com a fonte, a protoboard, as duas placas, o LM35, o capacitor, os resistores e as tensões. Gerada por `python3 montagem.py`.
- `diagram.json`: a mesma montagem no formato do Wokwi, para simular o ATmega328P.
- `lm35.chip.json` + `lm35.chip.c`: custom chip do LM35 para o Wokwi, que não tem esse sensor como peça nativa.
- `wokwi.toml`: configuração para a extensão Wokwi do VS Code.

## Alimentação

| Canal da fonte DC | Ajuste | Alimenta |
|---|---|---|
| **CH1** | 30,7 V (~0,23 A medidos, ~7 W) | Só a lâmpada halógena de 60 W, sempre ligada. **Sem GND comum** com as placas |
| **CH2** | **5,00 V**, limite de corrente **~1 A** | Trilhos `+`/`−` de baixo da protoboard → Uno (pino `5V`), ESP32 (pino `5V`) e LM35 |

- Ajuste e meça o CH2 com o multímetro **antes** de ligar os fios nas placas. O pino `5V` do Uno não passa pelo regulador da placa: acima de 5,5 V o ATmega pode queimar.
- **Cada placa recebe energia por um só caminho: a USB ou o CH2, nunca os dois ao mesmo tempo.** No Uno, o pino `5V` fica em paralelo com a USB. A Espressif também orienta alimentar o DevKit por uma única fonte. Então:
  - **Para gravar o Uno:** desconecte o fio `5V` do Uno e o fio `D0`, e mantenha o `GND`.
  - **Para usar o monitor serial do ESP32:** desconecte o fio `5V` do ESP32 e mantenha o `GND`, que precisa continuar comum para a UART funcionar.
  - **Operação final:** as duas placas ficam no CH2, sem USB, e a telemetria é acompanhada pelo dashboard.
- Consumo esperado no CH2: ~50 mA do Uno e até ~250–300 mA do ESP32 com o Wi-Fi transmitindo. O limite de 1 A deixa folga.

## Placa ESP32 usada: NodeMCU ESP-32S v1.1 (38 pinos)

Os nomes dos pinos ficam impressos **no verso** da placa. O `montagem.svg` desenha a placa vista por baixo, como no verso.

| Lado (vista por baixo, USB embaixo) | Pinos, de cima para baixo |
|---|---|
| Esquerda | `GND` `P23` `P22` `TX` `RX` `P21` `GND` `P19` `P18` `P5` **`P17`** **`P16`** `P4` `P0` `P2` `P15` `SD1` `SD0` `CLK` |
| Direita | `3V3` `EN` `SVP` `SVN` `P34` `P35` `P32` `P33` `P25` `P26` `P27` `P14` `P12` **`GND`** `P13` `SD2` `SD3` `CMD` **`5V`** |

- **UART com o Uno: `P16` (RX2) e `P17` (TX2).** Os pinos marcados `TX`/`RX` são da UART0, ligada à USB da placa. Se o Uno estiver ligado neles, o ESP32 para de receber comandos pela USB (por exemplo, o `WIFI,...`).
- **Alimentação: pino `5V`.** Esta placa não tem pino `VIN`. Nunca ligue 5 V no `3V3`.

## Ligações na protoboard

Use a metade de cima (linhas `a`–`e`), com os trilhos de baixo (`+` = 5,00 V, `−` = GND):

| Coluna | Linha | Ligação |
|---|---|---|
| 4 | a | LM35 `+Vs` (pino da esquerda, com a face plana para frente) |
| 4 | b | Capacitor 100 nF (perna 1) |
| 4 | e | Jumper → trilho `+` |
| 6 | a | LM35 `Vout` (pino do meio) |
| 6 | d | Resistor 100 kΩ (perna 1) |
| 6 | e | Fio → Uno `A0` |
| 8 | a | LM35 `GND` (pino da direita) |
| 8 | b | Capacitor 100 nF (perna 2) |
| 8 | e | Jumper → trilho `−` |
| 10 | d | Resistor 100 kΩ (perna 2) |
| 10 | e | Jumper → trilho `−` |
| 14 | c | Resistor 1 kΩ (perna 1) |
| 14 | e | Fio → Uno `D1` (TX) |
| 18 | a | Fio → ESP32 **`P16`** (RX2) |
| 18 | c | Resistor 1 kΩ (perna 2) |
| 18 | d | Resistor 2 kΩ (perna 1) |
| 22 | d | Resistor 2 kΩ (perna 2) |
| 22 | e | Jumper → trilho `−` |
| 25 | a | Fio ← ESP32 **`P17`** (TX2) |
| 25 | e | Fio → Uno `D0` (RX). **Desconectar ao gravar o Uno** |
| trilho `+` | | CH2 `+`, Uno `5V`, ESP32 `5V` |
| trilho `−` | | CH2 `−`, Uno `GND`, ESP32 `GND` |

Funções das peças:
- **100 kΩ (pull-down em `A0`):** com o fio do `Vout` solto, `A0` vai a 0 V e o firmware acusa `FALHA LM35`. Sem ele, o pino flutua e pode exibir uma temperatura plausível e falsa.
- **100 nF (código `104`):** desacopla a alimentação do LM35. Se o sensor ficar dentro da caixa, ligado por fios longos, solde o capacitor nos próprios pinos do sensor.
- **1 kΩ / 2 kΩ:** baixam o TX de 5 V do Uno para ≈ 3,3 V no `P16` (RX2) do ESP32.

## Teste físico passo a passo

1. Monte tudo com o CH2 desligado. Ajuste o CH2 para 5,00 V / 1 A e meça.
2. Grave o Uno em modo real, com a USB ligada e os fios `5V` e `D0` do Uno desconectados:
   `make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM0`
3. Desconecte a USB do Uno e religue os fios `5V` e `D0`.
4. Para acompanhar pelo ESP32: desconecte o fio `5V` do ESP32, conecte a USB dele e abra
   `arduino-cli monitor -p /dev/ttyACM1 -c baudrate=115200`.
   Ligue o CH2. Envie `STATUS`: o campo `Frames RX` deve crescer cerca de 2 por segundo, e `SET,SP,28` deve gerar `[ATMEGA] ACK,SP`.
5. Abra o dashboard (`docs/index.html` ou o link do GitHub Pages) e confira a temperatura e o selo "Segurança: OK".

Conferências:
- **Tensão:** com o multímetro, `Vout` em mV dividido por 10 deve bater com a temperatura exibida (±0,5 °C). Exemplo: 0,280 V → 28 °C.
- **Calibração do Vref:** com o firmware rodando, meça a tensão no pino `AREF` do Uno (é a referência interna de cerca de 1,1 V, que varia de 1,0 a 1,2 V entre chips). Ajuste `ADC_VREF_MV` em `firmware-atmega/include/config.h` para o valor medido, em mV.
- **Resposta:** segure o LM35 entre os dedos. A temperatura deve subir alguns graus em menos de 1 minuto.
- **Falha de sensor:** solte o fio do `Vout`. Em cerca de 0,3 s a telemetria passa a `fault=1`, o dashboard mostra `Segurança: FALHA LM35` e o cooler é comandado a 100%. Ao reconectar, o estado volta ao normal depois de 1 s de leituras válidas.

Alternativa sem fios de UART entre as placas: deixe só o LM35 no Uno, as duas placas na USB e o CH2 desligado, e rode `python3 tools/usb_bridge.py`.

## Simulação no Wokwi

Limitações do Wokwi:
- O Wokwi **não tem peça de capacitor**. O 100 nF aparece só como nota de texto no diagrama; a posição real está no `montagem.svg` e na tabela acima.
- **O wokwi.com simula apenas a primeira placa** da lista de peças. O Uno vem primeiro e roda o firmware; o ESP32 aparece só como referência de montagem. O Wokwi não tem o NodeMCU ESP-32S; o diagrama usa o `board-esp32-devkit-c-v4`, que tem a mesma pinagem de 38 pinos (`16`, `17`, `5V`).
- O Wokwi não tem fonte de bancada: o CH2 aparece como nota ao lado dos trilhos.
- **O LM35 só aparece se os dois arquivos do custom chip estiverem no projeto**, com estes nomes exatos.

**No wokwi.com:**
1. Crie um projeto *Arduino Uno*.
2. Na aba `diagram.json`, apague o conteúdo e cole o deste diretório.
3. Clique na seta ao lado das abas → *New file…* e crie `lm35.chip.json`. Repita para `lm35.chip.c`, colando o conteúdo de cada um. Depois, recarregue o diagrama: o LM35 aparece acima da protoboard.
4. Compile o firmware: `make -C firmware-atmega SIM=0`.
5. No editor, pressione `F1` → *Upload Firmware and Start Simulation* e escolha `firmware-atmega/build/camara_termica.hex`.
6. Clique no LM35 durante a simulação para mudar a temperatura (0 a 120 °C).

**No VS Code (extensão Wokwi):** abra esta pasta. O `wokwi.toml` já aponta para o firmware, mas o custom chip precisa ser compilado antes para `lm35.chip.wasm` (veja a documentação de custom chips do Wokwi).
