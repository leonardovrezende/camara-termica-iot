# Câmara Térmica IoT (Projeto C — SE I)

Controlador PID em C bare metal no ATmega328P integrado a um ESP32 (MQTT) e dashboard web em página única.

## Estrutura
- `firmware-atmega/`: firmware C11 bare metal (`avr-gcc` + `avrdude`, zero bibliotecas Arduino).
  - `include/` e `src/`: módulos `scheduler` (Timer0 1 ms), `pid`, `adc` (dois LM35 em A0/A2, Vref 1,1 V), `sensor_fusion` (redundância dos LM35), `actuators` (só o cooler de 4 fios: PWM 25 kHz no Timer1/D10 e tacômetro no D9), `fan_monitor` (rpm e cooler parado), `lcd` (HD44780 4-bit), `encoder` (INT0/INT1 + botão + fim de curso), `menu`, `eeprom_cfg`, `protocol` (NMEA `*CS`), `plant_sim` (planta térmica de bancada), `safety` (falha do LM35 e sobretemperatura).
  - `tests/test_core.c`: testes unitários em host (`gcc`) para PID, anti-windup, convergência, protocolo, menu, segurança , redundância dos LM35 e monitor do cooler.
- `firmware-esp32/camara_esp32/`: sketch Arduino do ESP32 (`UART2` GPIO16/17 <-> ATmega, Wi-Fi salvo na NVS via serial, MQTT em `broker.emqx.io`).
- `docs/index.html`: dashboard web estático (MQTT over WSS + Chart.js, publicado via GitHub Pages sem build step).
- `docs/relatorio-tecnico.md`: relatório técnico do Projeto C.
- `hardware/wokwi/NN-etapa/`: uma pasta por etapa de montagem: `montagem.svg` (gerado por `montagem.py`, inclui fonte, protoboard e tensões), `diagram.json` do Wokwi (sem capacitor, e só a 1ª placa simula no wokwi.com), custom chip do LM35, `wokwi.toml`, ligações e roteiro de teste. Toda mudança estrutural de montagem ganha uma nova etapa.
- `tools/usb_bridge.py`: ponte USB de bancada (`/dev/ttyACM0` <-> `/dev/ttyACM1`) + servidor HTTP local em `:8080`.

## Comandos
- Testes unitários (host): `make -C firmware-atmega test`
- Voltímetro de bancada (sem multímetro; programa separado no A3 com divisor 100k/100k, saída a 38400 bps): `make -C firmware-atmega flash-diag PORT=/dev/ttyACM1` (depois regravar o firmware principal)
- Build e gravação no Uno em modo simulação (bancada sem maquete): `make -C firmware-atmega SIM=1 flash PORT=/dev/ttyACM0`
- Build e gravação no Uno em modo real (maquete com LM35): `make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM0`
- Compilar e gravar ESP32: `arduino-cli compile --upload --fqbn esp32:esp32:esp32 -p /dev/ttyACM1 firmware-esp32/camara_esp32`
- Ponte USB + Dashboard local: `python3 tools/usb_bridge.py` (primeira vez: `--wifi "SSID" "SENHA"`)

## Invariantes
- O ATmega328P nunca usa bibliotecas Arduino (`Arduino.h`, `Servo.h`, `LiquidCrystal.h`, etc.): tudo é acesso direto a registradores AVR.
- Nenhum conflito entre timers: Timer0 = scheduler 1 ms, Timer1 = PWM do cooler (`OC1B`/D10, modo 11, TOP = `OCR1A` = 320 → 25 kHz; não usar `ICR1` como TOP, o ICP1 é o D8 do LCD), Timer2 = livre. Tacômetro em `PCINT1`/D9.
- A carga térmica é uma lâmpada halógena de 60 W sempre ligada num canal próprio da fonte DC (fora da malha). O projeto não tem aquecedor controlado nem servo/damper: o único atuador é o cooler.
- Toda alteração de lógica pura (`pid`, `protocol`, `plant_sim`, `menu`, `safety`, `sensor_fusion`, `fan_monitor`) ganha teste de regressão em `tests/test_core.c` antes da correção.
- Credenciais Wi-Fi nunca entram no git (`secrets.h` está no `.gitignore`; preferência é gravar na NVS pelos comandos seriais `WIFI,<ssid>,<senha>` ou `WIFI_ENT,<ssid>,<usuario>,<senha>` para redes WPA2-Enterprise como `eduroam`).
- Redundância: o PID e a segurança usam só a temperatura conjunta de `fusion_update()` (média dos dois LM35; a maior se divergirem > 2 °C por 1 s; a válida se um falhar; `FUSION_INVALID_C` se os dois falharem, o que força cooler 100% no mesmo ciclo). Divergência e falha de um sensor são avisos (bits do campo `warn`, junto com o de cooler parado), não `fault`.
- Segurança térmica: com falha do LM35 ou sobretemperatura (`fault != 0`, limite de 75 °C da caixa de MDF), cooler `100%` via `safety_cooler_cmd()`. O modo SIM no boot vem só do build, nunca da EEPROM. Watchdog de 500 ms ativo no loop principal.
- Porta aberta (`A1 = LOW` ou `DOOR=1` no modo SIM) é só monitorada e reportada (LCD, telemetria e, no modo SIM, maior perda térmica da planta).

## Armadilhas
- **Toolchain fora do PATH nesta máquina:** `export PATH="$HOME/.local/opt/avr/usr/bin:$HOME/.local/opt/arduino-cli:$HOME/.arduino15/packages/arduino/tools/avrdude/8.0.0-arduino1/bin:$PATH"` (inclui `simavr`/`libsimavr` para rodar o `.elf` emulado).
- **ESP32 é um NodeMCU ESP-32S v1.1 (38 pinos, nomes no verso):** UART2 = `P16` (RX2) / `P17` (TX2); os pinos `RX`/`TX` são da USB (ligar o Uno neles bloqueia comandos pela USB, como `WIFI,...`). Alimentação pelo pino `5V` (não há `VIN`). Porta USB: CP2102 em `/dev/ttyUSB0`.
- **Divisor resistivo na UART:** `D1` (TX do Uno, 5 V) precisa passar por `1 kΩ` / `2 kΩ` antes de entrar no `GPIO16` (RX2 do ESP32, 3,3 V). Nunca ligar direto.
- **Upload USB no Uno na maquete:** desconectar o fio de `D0` (RX) vindo do ESP32 durante o `avrdude`, pois `D0/D1` são compartilhados com o conversor USB-Serial do Uno.
- **Alimentação (desde a etapa 02):** Uno e ESP32 pela USB do computador; o `5V` do Uno alimenta os LM35 pelo trilho + de baixo; o `5V` do ESP32 fica desligado (só GND, P16, P17). O CH2 da fonte vai a **12,0 V (~0,8 A)** no trilho + de cima, só para o fio vermelho do cooler Delta QUR0812SH (conector Dell 5 pinos: 1 amarelo tacômetro, 2 vermelho +12 V, 3 preto GND, 4 azul PWM, 5 chave). Os dois trilhos + nunca se encontram; GNDs todos comuns. Medir os dois trilhos antes de ligar.
- **Buffer RX do ESP32:** manter `Serial.setRxBufferSize(1024)` e `Serial2.setRxBufferSize(1024)` antes de `.begin()` para não truncar frames durante `mqtt.publish()`.
- **Wi-Fi do ESP32:** somente redes 2,4 GHz.
- **Uno Rev1/Rev2 (`2341:0001`, ATmega8U2 `bcdDevice 0.01`):** deixar o Uno transmitindo pela USB por vários minutos sem ninguém lendo `/dev/ttyACM0` corrompe o ring buffer de 128 bytes do chip auxiliar `8U2` (frames intercalados). Basta desplugar e replugar o cabo USB do Uno; na maquete isso não ocorre porque a UART vai direto por `D0/D1`.
