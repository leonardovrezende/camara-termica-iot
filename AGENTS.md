# Câmara Térmica IoT (Projeto C — SE I)

Controlador PID em C bare metal no ATmega328P integrado a um ESP32 (MQTT) e dashboard web em página única.

## Estrutura
- `firmware-atmega/`: firmware C11 bare metal (`avr-gcc` + `avrdude`, zero bibliotecas Arduino).
  - `include/` e `src/`: módulos `scheduler` (Timer0 1 ms + confirmação de largura do tacômetro), `pid`, `adc` (LM35 em A0, Vref 1,1 V), `actuators` (cooler 12 V 4 fios: PWM 25 kHz no Timer1/D10 e tacômetro `PCINT1` + confirmação LOW contínua no D9; servo TowerPro MG996R 360° da tampa: PWM 50 Hz no Timer2/D11), `fan_monitor` (filtro anti-crosstalk de 25 kHz, rpm e cooler parado), `lcd` (HD44780 via mochila I2C PCF8574, TWI bare metal 100 kHz em A4/A5, varredura `0x20..0x27`/`0x38..0x3F` + `ACK,LCD_XX` no boot), `encoder` (INT0/INT1 + botão + fim de curso), `menu` (clique curto edita; pressão longa de 800 ms sempre avança de tela; a EEPROM só é gravada pelo comando `SAVE` do dashboard), `eeprom_cfg`, `protocol` (NMEA `*CS`, 18 campos), `plant_sim` (planta térmica de bancada), `safety` (falha do LM35 e sobretemperatura, só no cooler), `servo_jog` (passos manuais de ~10° do servo 360°, ângulo estimado pela soma dos passos).
  - `tests/test_core.c`: testes unitários em host (`gcc`) para PID, anti-windup, convergência, protocolo, menu, segurança (LM35, sobretemperatura e cooler), passos do servo e monitor do cooler.
- `firmware-esp32/camara_esp32/`: sketch Arduino do ESP32 (`UART2` GPIO16/17 <-> ATmega, Wi-Fi salvo na NVS via serial, MQTT em `broker.emqx.io`).
- `docs/index.html`: dashboard web estático (MQTT over WSS + Chart.js, publicado via GitHub Pages sem build step).
- `docs/relatorio-tecnico.md`: relatório técnico do Projeto C.
- `hardware/kicad/`: esquemático elétrico oficial em KiCad 10 (`camara-termica.kicad_pro`, `camara-termica.kicad_sch`, `Camara.kicad_sym`, `sym-lib-table`, gerador `gen_schematic.py`, exports `esquematico.svg`, `esquematico.pdf` e `bom.csv`, validado com `kicad-cli sch erc` = 0 erros / 0 avisos).
- `hardware/montagem/`: 2 guias físicos limpos em **uma única protoboard de 840 pontos** (`montagem.py` → `pet-delta.svg`, `lab-completo.svg`, mapa minimalista 12/20 pinos e 6 resistores: 1× LM35 em A0, LCD I2C em A4/A5, encoder em D2–D4, cooler Delta 80 mm em D9/D10, servo MG996R em D11, fim de curso em A1, potência 12 V/6 V direta da fonte e trilho superior livre).
- `tools/usb_bridge.py`: ponte USB de bancada (`/dev/ttyACM0` <-> `/dev/ttyUSB0`) + servidor HTTP local em `:8080`.

## Comandos
- Testes unitários (host): `make -C firmware-atmega test`
- Voltímetro de bancada (sem multímetro; programa separado no A3 com divisor 100k/100k, saída a 38400 bps): `make -C firmware-atmega flash-diag PORT=/dev/ttyACM0` (depois regravar o firmware principal)
- Build e gravação no Uno em modo simulação (bancada sem maquete): `make -C firmware-atmega SIM=1 flash PORT=/dev/ttyACM0`
- Build e gravação no Uno em modo real (maquete com LM35): `make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM0`
- Compilar e gravar ESP32: `arduino-cli compile --upload --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 firmware-esp32/camara_esp32`
- Ponte USB + Dashboard local: `python3 tools/usb_bridge.py` (primeira vez: `--wifi "SSID" "SENHA"`)

## Invariantes
- O ATmega328P nunca usa bibliotecas Arduino (`Arduino.h`, `Servo.h`, `LiquidCrystal.h`, etc.): tudo é acesso direto a registradores AVR.
- Nenhum conflito entre timers: Timer0 = scheduler 1 ms + confirmação de largura de pulso do tacômetro (`PCINT1` em `PB1`/D9 cancela retornos a HIGH; Timer0 exige 2 ticks LOW contínuos, rejeitando acoplamento de 25 kHz), Timer1 = PWM 25 kHz do cooler (`OC1B`/D10, modo 11, TOP = `OCR1A` = 320), Timer2 = CTC 4 µs/tick gerando PWM 50 Hz do servo MG996R em `PB3`/D11.
- A carga térmica é uma lâmpada halógena de 60 W sempre ligada em 4 canais de 0–30 V em série isolados (Keithley 2 + 3, fora da malha). Os dois atuadores controlados pelo ATmega são o cooler 12 V 4 fios (D10) e o servo TowerPro MG996R 360° da tampa superior (D11, requisito 7 do enunciado), que empurra a tampa por baixo e deixa a gravidade fechar. O servo opera acoplado ao PID (`servo_jog_auto_update()`): abre `+3` passos (`SERVO_OPEN_STEPS`, curso calibrado na caixa que libera `door=1`) quando `cooler >= 70%` ou em falha térmica, e fecha 1 passo por vez quando `cooler <= 55%` parando e re-zerando `0°` assim que o fim de curso fecha (`door=0`, trava máxima de 5 passos). O ajuste manual (`←`/`→` no dashboard → `SET,SERVO_STEP,<n>` e tela `SERVO` no encoder) segue livre.
- Toda alteração de lógica pura (`pid`, `protocol`, `plant_sim`, `menu`, `safety`, `servo_jog`, `fan_monitor`) ganha teste de regressão em `tests/test_core.c` antes da correção.
- Credenciais Wi-Fi nunca entram no git (`secrets.h` está no `.gitignore`; preferência é gravar na NVS pelos comandos seriais `WIFI,<ssid>,<senha>` ou `WIFI_ENT,<ssid>,<usuario>,<senha>` para redes WPA2-Enterprise como `eduroam`).
- Segurança térmica: com falha do LM35 (`< 5 °C` ou `> 105 °C` por 300 ms) ou sobretemperatura (`≥ 75 °C`, limite da caixa de MDF), força cooler `100%` (`safety_cooler_cmd()`) e abre a tampa em `+3` passos pelo servo (`servo_jog_auto_update()`). O MG996R usado é versão **360° (rotação contínua)**: `1500 µs` = parado, cada passo gira `SERVO_STEP_MS = 60 ms` a `1360 µs` (abre) ou `1640 µs` (fecha) com `40 ms` de pausa. Tarefa do servo a cada 20 ms. O modo SIM no boot vem só do build, nunca da EEPROM. Watchdog de 500 ms ativo no loop principal.
- Tampa aberta (`A1 = LOW` ou `DOOR=1` no modo SIM) é só monitorada e reportada (LCD, telemetria e, no modo SIM, maior perda térmica da planta).

## Armadilhas
- **Toolchain fora do PATH nesta máquina:** `export PATH="$HOME/.local/opt/avr/usr/bin:$HOME/.local/opt/arduino-cli:$HOME/.arduino15/packages/arduino/tools/avrdude/8.0.0-arduino1/bin:$PATH"` (inclui `simavr`/`libsimavr` para rodar o `.elf` emulado).
- **ESP32 é um NodeMCU ESP-32S v1.1 (38 pinos, nomes no verso):** UART2 = `P16` (RX2) / `P17` (TX2); os pinos `RX`/`TX` são da USB (ligar o Uno neles bloqueia comandos pela USB, como `WIFI,...`). Alimentação pelo pino `5V` (não há `VIN`). Porta USB: CP2102 em `/dev/ttyUSB0`.
- **Divisor resistivo na UART:** `D1` (TX do Uno, 5 V) precisa passar por `1 kΩ` / `2,2 kΩ` antes de entrar no `GPIO16` (RX2 do ESP32, 3,3 V). Nunca ligar direto.
- **Upload USB no Uno na maquete:** desconectar o fio de `D0` (RX) vindo do ESP32 durante o `avrdude`, pois `D0/D1` são compartilhados com o conversor USB-Serial do Uno (sintoma: `not in sync: resp=0x00`). Alternativa sem mexer no fio, com o ESP32 na USB: segurar o ESP32 em reset pela linha RTS do CP2102 (`/dev/ttyUSB0`, RTS ligado e DTR desligado) durante o `avrdude`; em reset o TX2 fica em alta impedância.
- **Alimentação (Fonte 3 canais — Keithley 1 no Lab ou Fonte Multi-output no PET):** `12,0 V / 0,8 A` (`K1 CH1` / `PET MASTER` → **direto no cooler**); `6,0 V / 2,5 A` (`K1 CH2` / `PET SLAVE` → **direto no MG996R**); `5,0 V / 1,2 A` (`K1 CH3` / `PET 5V-3A` → Uno/ESP/LCD no trilho inferior da única protoboard — **sempre desligar 5 V antes de plugar USB**). Trilho superior fica 100% livre. Estrela de GND unindo os **3 bornes pretos `−`** na própria fonte (**nunca usar o borne amarelo `GND` de chassi da fonte do PET!**) e GND do LM35 dedicado ao 2º pino `GND` do Uno. `K2 + K3` (4× 0–30 V em série) ficam totalmente isoladas na lâmpada halógena.
- **Buffer RX do ESP32:** manter `Serial.setRxBufferSize(1024)` e `Serial2.setRxBufferSize(1024)` antes de `.begin()` para não truncar frames durante `mqtt.publish()`.
- **Wi-Fi do ESP32:** somente redes 2,4 GHz.
- **Encoder KY-040 (5 pinos):** ligar o pino `+` no `+5 V` — sem `+5 V`, os pull-ups onboard de `10 kΩ` acoplam `CLK` e `DT` e girar não registra passos (só o botão `SW` funciona).
- **Uno Rev1/Rev2 (`2341:0001`, ATmega8U2 `bcdDevice 0.01`):** deixar o Uno transmitindo pela USB por vários minutos sem ninguém lendo `/dev/ttyACM0` corrompe o ring buffer de 128 bytes do chip auxiliar `8U2` (frames intercalados). Basta desplugar e replugar o cabo USB do Uno; na maquete isso não ocorre porque a UART vai direto por `D0/D1`.
