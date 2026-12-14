# Câmara Térmica IoT: Controle PID (Projeto C)

**Disciplina:** Sistemas Embarcados I (ELE15942) · 2026/2  
**Equipe:** Leonardo Rezende, Leonardo Roxo  
**Objetivo:** Controlador PID bare metal em ATmega328P para refrigeração de racks de servidores, com interface local (LCD 16×2 + encoder rotativo) e telemetria/sintonia remota em nuvem via ESP32 + MQTT.

---

## 1. Arquitetura do Sistema

```text
  [2× LM35 + Fim de Curso] ──► [ATmega328P (C bare metal)] ──► [Cooler 12V 4 fios (PWM + tacômetro)]
  [Lâmpada halógena sempre ligada (carga térmica, fora da malha)]
  [LCD 16×2 + Encoder ] ◄──►   Time-Triggered (1 ms)
                                      │ UART 38400 bps (NMEA *CS)
                                      ▼
                             [ESP32 (Wi-Fi + MQTT)]
                                      │ broker.emqx.io (TCP 1883 / WSS 8084)
                                      ▼
                             [Dashboard Web (docs/index.html)]
```

### Alocação de Timers no ATmega328P (16 MHz, zero conflito)
| Timer | Modo | Frequência | Uso |
|---|---|---|---|
| **Timer0** | CTC (`OCR0A=249`, prescaler 64) | 1000 Hz (1 ms) | Tick do Time-Triggered Scheduler |
| **Timer1** | Phase-Correct PWM, modo 11 (TOP = `OCR1A` = 320, prescaler 1) | 25 kHz | `OC1B` (D10): fio azul (PWM) do cooler de 4 fios |
| **Timer2** | — | — | Livre |

---

## 2. Mapa de Pinos

### ATmega328P (Arduino Uno)
| Pino Uno | AVR | Função | Observação elétrica |
|---|---|---|---|
| **D0** | `PD0` | UART RX | ← ESP32 `P17`/GPIO17 (TX2). Desconectar durante upload USB do Uno |
| **D1** | `PD1` | UART TX | → **Divisor 1 kΩ / 2 kΩ** → ESP32 `P16`/GPIO16 (RX2) |
| **D2** | `PD2` | Encoder CLK (`INT0`) | `INPUT_PULLUP`, quadratura por interrupção |
| **D3** | `PD3` | Encoder DT (`INT1`) | `INPUT_PULLUP`, quadratura por interrupção |
| **D4** | `PD4` | Encoder SW (botão) | `INPUT_PULLUP` (clique curto = edita/avança; segurar 0,8 s = salva EEPROM) |
| **D5** | `PD5` | LCD D4 | HD44780 modo 4 bits |
| **D6** | `PD6` | LCD D5 | HD44780 modo 4 bits |
| **D7** | `PD7` | LCD D6 | HD44780 modo 4 bits |
| **D8** | `PB0` | LCD D7 | HD44780 modo 4 bits |
| **D9** | `PB1` | Tacômetro do cooler (fio amarelo, via 1 kΩ) | `PCINT1` com pull-up interno; 2 pulsos por volta |
| **D10** | `PB2` | PWM do cooler (fio azul, via 200 Ω) | `OC1B`, 25 kHz |
| **D11** | `PB3` | Livre | |
| **D12** | `PB4` | LCD RS | Seleção comando/dado |
| **D13** | `PB5` | LCD E | Enable |
| **A0** | `PC0` | LM35 1 (`Vout`) | `ADC0` com referência interna `1,1 V` (0 a 110 °C, média 16×). Pull-down de `100 kΩ` para o GND (fio solto → LM35 falho) |
| **A2** | `PC2` | LM35 2 (`Vout`) | `ADC2`, lado a lado com o LM35 1 (redundância). Mesmo pull-down de `100 kΩ` |
| **A1** | `PC1` | Fim de curso KW4-3Z-3 | `INPUT_PULLUP`; ligar **COM → GND** e **NC → A1** (porta aberta = LOW) |
| **A4/A5** | `PC4/PC5` | Livres (I2C) | Reservados caso se adote mochila I2C no LCD |

### ESP32 (NodeMCU ESP-32S v1.1, 38 pinos; nomes impressos no verso)
| Pino ESP32 | Função |
|---|---|
| `P16` (GPIO16, RX2) | Recebe TX do Uno **após divisor 1 kΩ / 2 kΩ (3,3 V)** |
| `P17` (GPIO17, TX2) | Envia direto para `D0` (RX) do Uno |
| `TX` / `RX` | UART0 da USB: **não ligar ao Uno** |
| `5V` | Alimentação 5,00 V (CH2). A placa não tem pino `VIN` |
| `P2` (GPIO2) | LED azul de status (pisca rápido = conectando; lento = MQTT OK; fixo = telemetria ativa) |
| `GND` | GND comum com Arduino Uno e fonte 12 V / 5 V |

---

## 3. Checklist de Segurança Elétrica (Montagem no Laboratório)

1. **Fonte DC de bancada, canais independentes:**
   - **Canal da lâmpada:** a lâmpada halógena de 60 W fica sempre ligada e fora do controle do ATmega. Na bancada, com 30,7 V, ela puxou cerca de 0,23 A (~7 W). Esse canal **não** precisa de GND comum com as placas.
   - **Canal da lógica (5,0 V):** ajuste a tensão para **5,00 V** e o limite de corrente para **~1 A** com o canal desligado das placas, e só então conecte. Esse canal alimenta o Uno (pino `5V`), o ESP32 (pino `VIN`/`5V`) e o LM35 pelos barramentos da protoboard. Detalhes e ressalvas sobre USB em `hardware/wokwi/01-medicao-temperatura/README.md`.
2. **Divisor resistivo na UART (obrigatório):** `D1 (TX Uno)` → `1 kΩ` → nó (`P16`/RX2 do ESP32) → `2 kΩ` → `GND`. Nunca ligue 5 V direto no GPIO do ESP32.
3. **Cooler Delta QUR0812SH (12 V, 0,50 A, 4 fios, conector Dell de 5 pinos)** (etapa 02, ver `hardware/wokwi/02-redundancia-cooler/README.md`):
   - Pino 1 amarelo (tacômetro) → `1 kΩ` → `D9`; pino 2 vermelho → `+12 V` (CH2); pino 3 preto → `GND`; pino 4 azul (PWM) → `200 Ω` → `D10`; pino 5 é só chave.
   - O cooler tem driver próprio: não há transistor nem diodo. Antes de ligar ao Uno, alimente só vermelho/preto e teste azul e amarelo com o voltímetro do próprio Uno (`make -C firmware-atmega flash-diag`, divisor 100k/100k no `A3`): só ligue se der `OK` (≤ 5,5 V).
   - O `GND` do CH2 precisa ser comum ao `GND` da lógica (o PWM e o tacômetro são referidos a ele).
4. **LCD 1602A paralelo:** `VSS → GND`, `VDD → 5V`, `VO → pino central do potenciômetro 10 kΩ` (contraste), `RW → GND`, `A → 5V` (via 220 Ω se a placa não tiver resistor onboard), `K → GND`.
5. **Segurança térmica:** a caixa de MDF suporta até `75 °C`. Acima disso o firmware força o cooler a 100% e sinaliza `SOBRETEMP` (a lâmpada não é desligável pelo sistema, então desligue o canal dela manualmente se o alarme persistir).

---

## 4. Como Compilar, Testar e Gravar

### ATmega328P (C bare metal, sem bibliotecas Arduino)
```bash
cd firmware-atmega

# 1. Testes unitários no PC (PID, anti-windup, protocolo, planta, menu)
make test

# 2. Compilar e gravar em modo SIMULAÇÃO (bancada sem LM35/maquete)
make SIM=1 flash PORT=/dev/ttyACM0

# 3. Compilar e gravar em modo REAL (na maquete com LM35)
make SIM=0 flash PORT=/dev/ttyACM0
```

### ESP32 (Arduino CLI)
```bash
arduino-cli compile --fqbn esp32:esp32:esp32 firmware-esp32/camara_esp32
arduino-cli upload  --fqbn esp32:esp32:esp32 -p /dev/ttyACM1 firmware-esp32/camara_esp32
```

### Montagem por etapas (Wokwi)
Cada etapa da montagem tem uma vista de montagem (`montagem.svg`, com fonte, protoboard e tensões), um `diagram.json` do Wokwi, a tabela de ligações e o roteiro de teste em `hardware/wokwi/`:
- [`01-medicao-temperatura`](hardware/wokwi/01-medicao-temperatura/README.md): Uno + ESP32 + LM35.
- [`02-redundancia-cooler`](hardware/wokwi/02-redundancia-cooler/README.md): segundo LM35 (redundância) + cooler Delta de 4 fios (PWM 25 kHz + tacômetro), placas na USB e CH2 em 12 V.

### Configurar Wi-Fi do ESP32 (sem recompilar)
Pela serial USB (`115200 bps`) ou pelo terminal do `usb_bridge.py`:
```text
WIFI,NomeDaSuaRede,SuaSenha
WIFI_ENT,eduroam,seu.login@ufes.br,SuaSenha
STATUS
```
As credenciais ficam gravadas na NVS do ESP32 (suporta WPA2-PSK e WPA2-Enterprise PEAP). Se trocar de rede no dia da apresentação, basta mandar um novo `WIFI,...` ou `WIFI_ENT,...`.

### Teste ponta a ponta em casa (sem fios entre Uno e ESP32)
```bash
python3 tools/usb_bridge.py --avr /dev/ttyACM0 --esp /dev/ttyACM1
```
Em seguida, abra `docs/index.html` no navegador, acesse o link publicado em `https://leonardovrezende.github.io/camara-termica-iot/` ou use o servidor local aberto pelo próprio script em `http://localhost:8080`.

---

## 5. Protocolo Serial (ATmega ↔ ESP32 @ 38400 bps)

Frames ASCII terminados em `\n` com checksum XOR opcional em entrada manual e obrigatório na saída (`*XX`):

- **Telemetria (ATmega → ESP32, 2 Hz):**
  `T,<temp>,<sp>,<err>,<P>,<I>,<D>,<cooler%>,<door>,<kp>,<ki>,<kd>,<sim>,<fault>,<t1>,<t2>,<warn>,<rpm>*CS`
  - `temp`: temperatura conjunta dos dois LM35, a que o PID e a segurança usam (média; a maior leitura se divergirem > 2 °C por 1 s; só a válida se uma falhar; `-99.00` se as duas falharem). `t1`/`t2`: leituras de `A0`/`A2`.
  - `warn`: bits `1` = LM35 1 falhou, `2` = LM35 2 falhou, `4` = leituras divergentes, `8` = cooler parado (comandado ≥ 30% e < 300 rpm por 3 s). São avisos, não falhas: o sistema segue controlando.
  - `rpm`: rotação do cooler pelo tacômetro (estimada a partir do comando no modo SIM).
  - `fault`: `0` = OK, `1` = falha de sensor (os dois LM35 fora de 5–105 °C; cooler a 100% na hora), `2` = sobretemperatura (≥ 75 °C por 300 ms, libera ≤ 70 °C). Com falha ativa: cooler 100% e PID em espera.
- **Boot:** `ACK,BOOT_OK` (ou `ACK,BOOT_WDT` se o reset veio do watchdog de 500 ms e o bootloader preservou o `MCUSR`). O modo simulação/real no boot vem só do build (`SIM=0/1`), nunca da EEPROM.
- **Comandos (ESP32 → ATmega):**
  - `SET,PID,<kp>,<ki>,<kd>,<sp>*CS`
  - `SET,KP,<v>*CS` · `SET,KI,<v>*CS` · `SET,KD,<v>*CS` · `SET,SP,<v>*CS`
  - `SET,SIM,<0|1>*CS` · `SET,DOOR,<0|1>*CS` (porta simulada, só no modo SIM) · `SET,SKEW,<°C>*CS` (desvio somado ao LM35 2 no modo SIM, para testar o aviso de divergência; zera ao trocar de modo)
  - `RESET_I*CS` · `SAVE*CS` · `PING*CS`
