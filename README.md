# Câmara Térmica IoT: Controle PID (Projeto C)

**Disciplina:** Sistemas Embarcados I (ELE15942) · 2026/2  
**Equipe:** Leonardo Rezende, Leonardo Roxo  
**Objetivo:** Controlador PID bare metal em ATmega328P para refrigeração de racks de servidores, com interface local (LCD 16×2 + encoder rotativo) e telemetria/sintonia remota em nuvem via ESP32 + MQTT.

---

## 1. Arquitetura do Sistema

```text
  [LM35 + Fim de Curso] ──► [ATmega328P (C bare metal)] ──► [Cooler 12V (TIP122) + Servo SG90 + Resistor 22Ω/25W]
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
| **Timer1** | Fast PWM (`ICR1=39999`, prescaler 8) | 50 Hz (20 ms) | `OC1A` (D9): Servo SG90 · `OC1B` (D10): Carga térmica 22 Ω/25 W |
| **Timer2** | Phase-Correct PWM (prescaler 128) | ~245 Hz | `OC2A` (D11): Cooler 12 V via TIP122 + 1N4007 |

---

## 2. Mapa de Pinos

### ATmega328P (Arduino Uno)
| Pino Uno | AVR | Função | Observação elétrica |
|---|---|---|---|
| **D0** | `PD0` | UART RX | ← ESP32 `GPIO17` (TX2). Desconectar durante upload USB do Uno |
| **D1** | `PD1` | UART TX | → **Divisor 1 kΩ / 2 kΩ** → ESP32 `GPIO16` (RX2) |
| **D2** | `PD2` | Encoder CLK (`INT0`) | `INPUT_PULLUP`, quadratura por interrupção |
| **D3** | `PD3` | Encoder DT (`INT1`) | `INPUT_PULLUP`, quadratura por interrupção |
| **D4** | `PD4` | Encoder SW (botão) | `INPUT_PULLUP` (clique curto = edita/avança; segurar 0,8 s = salva EEPROM) |
| **D5** | `PD5` | LCD D4 | HD44780 modo 4 bits |
| **D6** | `PD6` | LCD D5 | HD44780 modo 4 bits |
| **D7** | `PD7` | LCD D6 | HD44780 modo 4 bits |
| **D8** | `PB0` | LCD D7 | HD44780 modo 4 bits |
| **D9** | `PB1` | Servo SG90 (sinal) | `OC1A`, 50 Hz hardware (0,6 ms a 2,3 ms) |
| **D10** | `PB2` | SparkFun PRT-11214 (CTL) | `OC1B`, PWM 50 Hz para resistor 22 Ω / 25 W |
| **D11** | `PB3` | Base TIP122 (via 1 kΩ) | `OC2A`, PWM ~245 Hz para Cooler 12 V |
| **D12** | `PB4` | LCD RS | Seleção comando/dado |
| **D13** | `PB5` | LCD E | Enable |
| **A0** | `PC0` | LM35 (`Vout`) | `ADC0` com referência interna `1,1 V` (0 a 110 °C, média 16×) |
| **A1** | `PC1` | Fim de curso KW4-3Z-3 | `INPUT_PULLUP`; ligar **COM → GND** e **NC → A1** (porta aberta = LOW) |
| **A4/A5** | `PC4/PC5` | Livres (I2C) | Reservados caso se adote mochila I2C no LCD |

### ESP32 (ESP32-WROOM-32)
| Pino ESP32 | Função |
|---|---|
| `GPIO16` (RX2) | Recebe TX do Uno **após divisor 1 kΩ / 2 kΩ (3,3 V)** |
| `GPIO17` (TX2) | Envia direto para `D0` (RX) do Uno |
| `GPIO2` | LED de status (pisca rápido = conectando; lento = MQTT OK; fixo = telemetria ativa) |
| `GND` | GND comum com Arduino Uno e fonte 12 V / 5 V |

---

## 3. Checklist de Segurança Elétrica (Montagem no Laboratório)

1. **Fonte de bancada:** ajustar para **12,0 V** com limite de corrente em **2,5 A a 3,0 A** antes de energizar.
2. **Regulador LM2596 (12 V → 5 V):** medir na saída com multímetro e ajustar o trimpot para **5,00 V** **antes** de conectar Arduino, ESP32, LCD e Servo SG90.
3. **Divisor resistivo na UART (obrigatório):** `D1 (TX Uno)` → `1 kΩ` → nó (`GPIO16 RX2 ESP32`) → `2 kΩ` → `GND`. Nunca ligar 5 V direto no GPIO do ESP32.
4. **Cooler 12 V + TIP122 + 1N4007:**
   - Pinagem frontal do TIP122: **1 = Base**, **2 = Coletor**, **3 = Emissor**.
   - `D11` → `1 kΩ` → Base (1); Emissor (3) → `GND`; Coletor (2) → negativo do cooler; positivo do cooler → `+12 V`.
   - **Diodo 1N4007** em antiparalelo nos terminais do cooler (faixa/cátodo no `+12 V`, ânodo no Coletor do TIP122).
5. **Resistor 22 Ω / 25 W (SparkFun PRT-11214):** alimentar o barramento de carga com `12 V` (~0,55 A, ~6,5 W: aquece bem sem sobrecarregar); sinal `CTL` vem de `D10` do Uno. Quando a porta abre (`A1 = LOW`), o firmware zera o aquecedor por segurança e abre o damper.
6. **LCD 1602A paralelo:** `VSS → GND`, `VDD → 5V`, `VO → pino central do potenciômetro 10 kΩ` (contraste), `RW → GND`, `A → 5V` (via 220 Ω se a placa não tiver resistor onboard), `K → GND`.
7. **GND comum:** interligar `GND` da fonte 12 V, saída do LM2596, Arduino Uno, ESP32, TIP122 e PRT-11214.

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
Cada etapa da montagem tem um `diagram.json` do Wokwi, ligações e roteiro de teste em `hardware/wokwi/`:
- [`01-medicao-temperatura`](hardware/wokwi/01-medicao-temperatura/README.md): Uno + ESP32 + LM35.

### Configurar Wi-Fi do ESP32 (sem recompilar)
Pela serial USB (`115200 bps`) ou pelo terminal do `usb_bridge.py`:
```text
WIFI,NomeDaSuaRede,SuaSenha
STATUS
```
As credenciais ficam gravadas na NVS do ESP32. Se trocar de rede no dia da apresentação, basta mandar um novo `WIFI,...`.

### Teste ponta a ponta em casa (sem fios entre Uno e ESP32)
```bash
python3 tools/usb_bridge.py --avr /dev/ttyACM0 --esp /dev/ttyACM1
```
Em seguida, abra `docs/index.html` no navegador, acesse o link publicado em `https://leonardovrezende.github.io/camara-termica-iot/` ou use o servidor local aberto pelo próprio script em `http://localhost:8080`.

---

## 5. Protocolo Serial (ATmega ↔ ESP32 @ 38400 bps)

Frames ASCII terminados em `\n` com checksum XOR opcional em entrada manual e obrigatório na saída (`*XX`):

- **Telemetria (ATmega → ESP32, 2 Hz):**
  `T,<temp>,<sp>,<err>,<P>,<I>,<D>,<cooler%>,<servo°>,<heater%>,<door>,<kp>,<ki>,<kd>,<sim>,<fault>*CS`
  - `fault`: `0` = OK, `1` = falha do LM35 (leitura < 5 °C ou > 105 °C por 300 ms), `2` = sobretemperatura (≥ 75 °C por 300 ms, libera ≤ 70 °C). Com falha ativa: lâmpada 0%, cooler 100%, damper 165° e PID em espera.
- **Boot:** `ACK,BOOT_OK` (ou `ACK,BOOT_WDT` se o reset veio do watchdog de 500 ms e o bootloader preservou o `MCUSR`). O modo simulação/real no boot vem só do build (`SIM=0/1`), nunca da EEPROM.
- **Comandos (ESP32 → ATmega):**
  - `SET,PID,<kp>,<ki>,<kd>,<sp>*CS`
  - `SET,KP,<v>*CS` · `SET,KI,<v>*CS` · `SET,KD,<v>*CS` · `SET,SP,<v>*CS`
  - `SET,HEAT,<0..100>*CS` · `SET,SIM,<0|1>*CS` · `SET,DOOR,<0|1>*CS`
  - `RESET_I*CS` · `SAVE*CS` · `PING*CS`
