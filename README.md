# Câmara Térmica IoT: Controle PID (Projeto C)

Disciplina: Sistemas Embarcados I (ELE15942), 2026/2  
Equipe: Leonardo Rezende e Leonardo Roxo  

Controlador PID em C11 bare metal no ATmega328P para controle térmico de uma câmara com lâmpada halógena de 60 W. O sistema atua sobre um cooler 12 V de 4 fios (PWM de 25 kHz) e um servomotor TowerPro MG996R na tampa superior (PWM de 50 Hz, movido em passos manuais de ~10° pelas setas do teclado no dashboard ou pelo encoder), conta com interface local (LCD 16x2 I2C e encoder rotativo) e envia telemetria em tempo real via ESP32 e MQTT para um dashboard web.

Links diretos: [Dashboard Web ao vivo](https://leonardovrezende.github.io/camara-termica-iot/) | [Relatório técnico](docs/relatorio-tecnico.md) | [Esquemático elétrico (PDF)](hardware/kicad/esquematico.pdf) | [Guias de montagem](hardware/montagem/README.md)

## 1. Arquitetura do sistema

```text
  [LM35 + Fim de Curso] ──► [ATmega328P (C11 bare metal)] ──► [Cooler 12 V 4 fios (PWM + tacômetro)]
                                                          └──► [Servo MG996R 6 V (tampa superior)]
  [Lâmpada halógena 60 W sempre ligada em fonte isolada (carga térmica, fora da malha)]
  [LCD 16x2 I2C + Encoder] ◄──►  Time-Triggered (1 ms)
                                       │ UART 38400 bps (NMEA *CS, 18 campos)
                                       ▼
                              [ESP32 (Wi-Fi + MQTT)]
                                       │ broker.emqx.io (TCP 1883 / WSS 8084)
                                       ▼
                              [Dashboard Web (docs/index.html)]
```

### Alocação de timers no ATmega328P (16 MHz)

| Timer | Modo | Frequência | Uso |
|---|---|---|---|
| Timer0 | CTC (`OCR0A = 249`, prescaler 64) | 1000 Hz (1 ms) | Tick do escalonador e holdoff de 2 ms do tacômetro (`D9`) |
| Timer1 | Phase-Correct PWM modo 11 (`OCR1A = 320`, prescaler 1) | 25 kHz | `OC1B` (`D10`): sinal PWM do cooler 4 fios |
| Timer2 | CTC (`4 us/tick`, prescaler 64) | 50 Hz (20 ms) | `PB3` (`D11`): pulso de 1500 us (parado), 1360 us (sentido positivo) e 1640 us (sentido negativo) do servo MG996R 360° |

## 2. Mapa de pinos (12 de 20 pinos do Uno)

Pinos livres: `D5`, `D6`, `D7`, `D8`, `D12`, `D13`, `A2` e `A3`.

### ATmega328P (Arduino Uno)

| Pino Uno | AVR | Função | Observação elétrica |
|---|---|---|---|
| `D0` | `PD0` | UART RX | Recebe `P17` (TX2) do ESP32. Desconectar durante upload USB do Uno |
| `D1` | `PD1` | UART TX | Divisor `1 kΩ / 2,2 kΩ` antes de entrar em `P16` (RX2) do ESP32 |
| `D2` | `PD2` | Encoder CLK (`INT0`) | `INPUT_PULLUP`, quadratura por interrupção |
| `D3` | `PD3` | Encoder DT (`INT1`) | `INPUT_PULLUP`, quadratura por interrupção |
| `D4` | `PD4` | Encoder SW | `INPUT_PULLUP` (clique curto entra/sai da edição ou avança nas telas sem edição; segurar 0,8 s sempre vai para a próxima tela) |
| `D9` | `PB1` | Tacômetro do cooler | Via `1 kΩ`, interrupção `PCINT1` com holdoff de 2 ms, 2 pulsos/volta |
| `D10` | `PB2` | PWM do cooler | `OC1B` a 25 kHz, via `2x100 Ω` em série |
| `D11` | `PB3` | PWM do servo MG996R 360° | 50 Hz por Timer2 (`1500 us` parado), via `330 Ω` |
| `A0` | `PC0` | LM35 (`Vout`) | `ADC0` com referência interna `1,1 V` (0 a 110 °C), pull-down de `100 kΩ` e GND dedicado ao 2º pino GND do Uno |
| `A1` | `PC1` | Fim de curso `KW4-3Z-3` | `INPUT_PULLUP`; ligar `COM` ao GND e `NC` a `A1` (`LOW` = tampa aberta) |
| `A4` | `PC4` | LCD I2C SDA | TWI bare metal a 100 kHz, autodetecção `0x27`/`0x3F` |
| `A5` | `PC5` | LCD I2C SCL | TWI bare metal a 100 kHz |

### ESP32 (NodeMCU ESP-32S v1.1, 38 pinos)

| Pino ESP32 | Função |
|---|---|
| `P16` (GPIO16, RX2) | Recebe TX do Uno após o divisor `1 kΩ / 2,2 kΩ` (3,3–3,4 V) |
| `P17` (GPIO17, TX2) | Envia direto para `D0` (RX) do Uno |
| `TX` / `RX` | UART0 da USB (não ligar ao Uno) |
| `5V` | Alimentação 5,0 V pelo trilho inferior da protoboard (a placa não tem pino `VIN`) |
| `P2` (GPIO2) | LED azul de status (pisca rápido conectando; lento no MQTT; fixo com telemetria) |
| `GND` | GND comum com o Uno e os canais de potência |

## 3. Segurança elétrica e alimentação

1. Potência direta nos atuadores: `+12,0 V / 0,8 A` (cooler Delta 80 mm) e `+6,0 V / 2,5 A` (servo MG996R) saem direto da fonte para cada atuador, sem passar pela protoboard. O trilho superior da protoboard fica vazio.
2. Estrela de GND: una os três bornes pretos `−` na saída da fonte (na fonte do PET, não use os bornes amarelos `GND`, que são terra de chassi). O `GND` do LM35 vai sozinho ao 2º pino `GND` do Uno.
3. Proteção USB: desligue ou desconecte os `5,0 V` da fonte antes de plugar o cabo USB no Uno ou no ESP32.
4. Divisor na UART: nunca ligue `D1` (5 V) direto em `P16` (3,3 V) do ESP32; passe sempre por `1 kΩ / 2,2 kΩ`.
5. Lâmpada halógena isolada: no laboratório, os 4 canais de 0 a 30 V em série (Keithley 2 e 3) alimentam a lâmpada sem compartilhar GND com as placas.
6. Proteção térmica no firmware: com falha do LM35 (abaixo de 5 °C ou acima de 105 °C por 300 ms) ou sobretemperatura (75 °C ou mais), o ATmega força o cooler a 100%. A tampa não entra na proteção: continua só no controle manual.

### Servo da tampa em passos manuais (MG996R 360°)

O servo só se move por comando manual, um passo de ~10° por vez: não há automação ligada ao cooler nem à proteção térmica.

- **Dashboard:** setas `←` e `→` do teclado (ou os botões `◀ −10°` e `+10° ▶`). Cada toque publica na hora `{"servo_step": -1}` ou `{"servo_step": 1}` no tópico `.../cmd`, sem botão de confirmar. Segurar a tecla não repete o passo, e as setas são ignoradas enquanto se digita num campo. O mostrador circular e o card do topo mostram o ângulo estimado.
- **Encoder:** tela `SERVO (TAMPA)`, a um passo anti-horário da tela inicial. Clique para entrar no modo de passos (`>GIRE: 10°/PASSO`): cada passo do encoder vira um passo do servo no mesmo sentido (horário = positivo). A linha de baixo mostra `Ang~120° (est.)`, ou `Ang~120° gira+3` com passos na fila. Novo clique sai do modo; segurar o botão por 0,8 s também sai e vai para a próxima tela.
- **Como o passo funciona:** o MG996R 360° não informa a posição; o pulso escolhe só sentido e velocidade. Cada passo é um giro de `SERVO_STEP_MS = 60 ms` (3 quadros de 50 Hz) a `1360 us` (positivo) ou `1640 us` (negativo), seguido de `40 ms` parado, para que todo passo parta do repouso. Passos opostos na fila se cancelam, e a fila vai até 36 passos (uma volta) em cada sentido. O ângulo mostrado é só a soma dos passos (`0..359°`, começa em 0 no boot). **Calibração:** os 60 ms são estimativa; na caixa, dê 36 passos e confira se o servo deu uma volta, ajustando `SERVO_STEP_MS` (múltiplo de 20 ms) em `include/config.h`.

## 4. Esquemático oficial e guias de montagem

- Esquemático elétrico oficial (KiCad 10, `kicad-cli sch erc` com 0 erros e 0 avisos): [`hardware/kicad/esquematico.svg`](hardware/kicad/esquematico.svg), [`hardware/kicad/esquematico.pdf`](hardware/kicad/esquematico.pdf), lista de materiais [`hardware/kicad/bom.csv`](hardware/kicad/bom.csv) e projeto editável [`hardware/kicad/camara-termica.kicad_pro`](hardware/kicad/camara-termica.kicad_pro).
- Guias físicos para uma única protoboard de 840 pontos e 6 resistores: [`hardware/montagem/README.md`](hardware/montagem/README.md) com três desenhos específicos ([`pet-delta.svg`](hardware/montagem/pet-delta.svg), [`pet-foxconn.svg`](hardware/montagem/pet-foxconn.svg) e [`lab-completo.svg`](hardware/montagem/lab-completo.svg)).
- Histórico de etapas iniciais (Wokwi): [`01-medicao-temperatura`](hardware/wokwi/01-medicao-temperatura/README.md) e [`02-redundancia-cooler`](hardware/wokwi/02-redundancia-cooler/README.md).

## 5. Como compilar, testar e gravar

### ATmega328P (C11 bare metal)

```bash
cd firmware-atmega

# 1. Testes unitários no host (PID, anti-windup, protocolo, menu, segurança e cooler)
make test

# 2. Compilar e gravar em modo simulação (bancada sem maquete)
make SIM=1 flash PORT=/dev/ttyACM0

# 3. Compilar e gravar em modo real (maquete com LM35)
make SIM=0 flash PORT=/dev/ttyACM0
```

### ESP32 (Arduino CLI)

```bash
arduino-cli compile --upload --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 firmware-esp32/camara_esp32
```

### Configurar Wi-Fi do ESP32 sem recompilar

Envie pela serial USB (`115200 bps`) ou pelo `usb_bridge.py`:

```text
WIFI,NomeDaSuaRede,SuaSenha
WIFI_ENT,eduroam,seu.login@ufes.br,SuaSenha
STATUS
```

As credenciais ficam salvas na NVS do ESP32 (suporta WPA2-PSK e WPA2-Enterprise PEAP).

### Ponte USB de bancada

```bash
python3 tools/usb_bridge.py --avr /dev/ttyACM0 --esp /dev/ttyUSB0
```

Abra `docs/index.html` no navegador, acesse `https://leonardovrezende.github.io/camara-termica-iot/` ou use o servidor local em `http://localhost:8080`.

## 6. Protocolo serial (ATmega <-> ESP32 a 38400 bps)

Frames ASCII terminados em `\n` com checksum XOR (`*XX`) obrigatório na saída e aceito como opcional na entrada manual.

Telemetria (ATmega -> ESP32, 2 Hz, 18 campos):

```text
T,<temp>,<sp>,<err>,<P>,<I>,<D>,<cooler%>,<door>,<kp>,<ki>,<kd>,<sim>,<fault>,<warn>,<rpm>,<servo_deg>,<servo_pend>*CS
```

- `temp`: leitura do LM35 em `A0` (valores fora de 5 a 105 °C por 300 ms disparam `fault = 1`).
- `cooler%`: comando PWM do cooler (0 a 100%).
- `servo_deg`: ângulo estimado do servo, soma dos passos executados (0 a 359°).
- `servo_pend`: passos ainda não concluídos, com sinal (`-3` = três passos no sentido negativo).
- `door`: `1` quando a tampa está aberta (`A1 = LOW`), `0` fechada.
- `fault`: `0` normal, `1` falha do LM35, `2` sobretemperatura (>= 75 °C, libera em <= 70 °C).
- `warn`: bit `8` indica cooler parado (comandado >= 30% e < 300 rpm por 3 s).
- `rpm`: rotação medida pelo tacômetro (estimada no modo SIM).

Boot: `ACK,BOOT_OK` (ou `ACK,BOOT_WDT` após reset pelo watchdog de 500 ms). O modo de simulação no boot vem apenas do build (`SIM=0/1`), nunca da EEPROM.

Comandos (ESP32 -> ATmega):
- `SET,PID,<kp>,<ki>,<kd>,<sp>*CS`
- `SET,KP,<v>*CS`, `SET,KI,<v>*CS`, `SET,KD,<v>*CS`, `SET,SP,<v>*CS`
- `SET,SIM,<0|1>*CS`, `SET,DOOR,<0|1>*CS` (porta simulada no modo SIM)
- `SET,SERVO_STEP,<n>*CS`: `n` passos manuais do servo (o sinal é o sentido; responde `ACK,SERVO_STEP`).
- `RESET_I*CS`, `SAVE*CS`, `PING*CS`

A gravação de Setpoint, Kp, Ki e Kd na EEPROM é feita só pelo comando `SAVE` (botão `Salvar EEPROM` do dashboard, que publica `{"save": true}`). O encoder não grava na EEPROM: valores editados nele valem até o próximo reset, a menos que sejam salvos pelo dashboard.
