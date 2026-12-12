# Etapa 01: medição de temperatura (Uno + ESP32 + LM35)

Primeiro teste físico, ainda sem maquete: confere a leitura real do LM35 pelo ATmega328P
e o caminho ATmega → ESP32 → MQTT → dashboard. Sem LCD, encoder, fim de curso, cooler, servo nem lâmpada.

Arquivos:
- `diagram.json`: montagem no formato Wokwi.
- `lm35.chip.json` + `lm35.chip.c`: custom chip do LM35 (o Wokwi não tem LM35 nativo), com controle deslizante de temperatura e saída de 10 mV/°C.
- `wokwi.toml`: para a extensão Wokwi do VS Code, aponta para o `.hex`/`.elf` gerado pelo `Makefile`.

## Ligações

| De | Para | Observação |
|---|---|---|
| LM35 `+Vs` | Uno `5V` | Pino da esquerda, com a face plana para você e os pinos para baixo |
| LM35 `Vout` | Uno `A0` | Pino do meio |
| LM35 `GND` | Uno `GND` | Pino da direita |
| Capacitor 100 nF | Entre `+Vs` e `GND` do LM35 | Desacoplamento, o mais perto possível do sensor (recomendado) |
| Resistor 100 kΩ | Entre `A0` e `GND` | **Pull-down:** com o fio do `Vout` solto, `A0` vai a 0 V e o firmware acusa `FALHA LM35`. Sem ele, o pino flutua e pode exibir uma temperatura plausível e falsa |
| Uno `D1` (TX) | `1 kΩ` → nó → ESP32 `RX2` (GPIO16) | **Divisor obrigatório**: 5 V → 3,3 V |
| nó do divisor | `2 kΩ` → `GND` | |
| ESP32 `TX2` (GPIO17) | Uno `D0` (RX) | Direto (3,3 V já é nível alto para o ATmega). **Desconectar durante o upload do Uno** |
| ESP32 `GND` | Uno `GND` | GND comum obrigatório |

Alimentação nesta etapa: Uno e ESP32 pelas respectivas USBs.

```text
 LM35 (face plana)        Arduino Uno                          ESP32 DevKit
   +Vs ──────┬─────────── 5V
           ═══ 100 nF
   GND ──────┴─────────── GND ─────────────┬────────────────── GND
                                           │
   Vout ───────┬───────── A0             [2k]
               │                           │
             [100k]       D1 (TX) ──[1k]───┴────────────────── RX2 (GPIO16)
               │          D0 (RX) ──────────────────────────── TX2 (GPIO17)
              GND
```

## Teste físico passo a passo

1. Monte o LM35 e o pull-down. **Deixe o fio `D0` desconectado.**
2. Grave o Uno em modo real:
   `make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM0`
3. Reconecte o fio `ESP32 TX2 → D0`.
4. Abra o monitor do ESP32:
   `arduino-cli monitor -p /dev/ttyACM1 -c baudrate=115200`
   Envie `STATUS`: o campo `Frames RX` deve crescer cerca de 2 por segundo. Comandos como `SET,SP,28` devem gerar `[ATMEGA] ACK,SP`.
5. Abra o dashboard (`docs/index.html` ou o link do GitHub Pages) e confira a temperatura.

Conferências:
- **Tensão:** com o multímetro, `Vout` em mV dividido por 10 deve bater com a temperatura exibida (±0,5 °C). Exemplo: 0,280 V → 28 °C.
- **Calibração do Vref:** com o firmware rodando, meça a tensão no pino `AREF` do Uno (é a referência interna de cerca de 1,1 V, que varia de 1,0 a 1,2 V entre chips). Ajuste `ADC_VREF_MV` em `firmware-atmega/include/config.h` para o valor medido, em mV.
- **Resposta:** segure o LM35 entre os dedos. A temperatura deve subir alguns graus em menos de 1 minuto.
- **Falha de sensor:** solte o fio do `Vout`. Em cerca de 0,3 s a telemetria passa a `fault=1` e o dashboard mostra `Segurança: FALHA LM35`. O comando vira cooler 100%, damper 165° e lâmpada 0%. Ao reconectar, o estado volta ao normal depois de 1 s de leituras válidas.

Alternativa sem fios entre as placas: ligue só o LM35 (e o pull-down) no Uno, deixe as duas placas na USB e rode `python3 tools/usb_bridge.py`.

## Simulação no Wokwi

**wokwi.com:** crie um projeto Arduino Uno, substitua o `diagram.json` e adicione `lm35.chip.json` e `lm35.chip.c` (botão "+" → *New file*). Para rodar o firmware bare metal em vez de um sketch, compile com `make -C firmware-atmega SIM=0`. Depois, no editor, pressione `F1` → *Upload Firmware and Start Simulation* e escolha `firmware-atmega/build/camara_termica.hex`. Clique no LM35 para mudar a temperatura.

**VS Code (extensão Wokwi):** abra esta pasta. O `wokwi.toml` já aponta para o firmware, mas o custom chip precisa estar compilado em `lm35.chip.wasm` (veja a documentação de custom chips do Wokwi).

O ESP32 entra no diagrama só como referência de montagem; a simulação executa apenas o ATmega328P.
