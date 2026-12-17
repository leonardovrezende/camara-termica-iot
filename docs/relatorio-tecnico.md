# Relatório Técnico: Câmara Térmica IoT com Controle PID

Disciplina: Sistemas Embarcados I (ELE15942), 2026/2  
Equipe: Leonardo Rezende, Leonardo Roxo  
Entrega: 16/12/2026

## 1. Objetivo do projeto

Este projeto implementa uma câmara térmica em escala reduzida para simular a refrigeração de um rack de servidores com controle em malha fechada. Em racks reais, a carga térmica varia ao longo do tempo e sistemas liga/desliga desperdiçam energia além de provocar oscilações de temperatura. A proposta substitui o acionamento binário por um controlador PID rodando em C bare metal no ATmega328P, combinado a um ESP32 que envia telemetria e recebe ajustes remotos em nuvem via MQTT.

A planta usa uma caixa de MDF de aproximadamente 30 x 20 x 20 cm com porta articulada. Uma lâmpada halógena de 60 W, sempre ligada num canal próprio da fonte DC, simula o calor dissipado pelos servidores. A carga térmica não é controlada pelo sistema, como num rack real em que a dissipação dos servidores é uma perturbação. O sistema mede a temperatura interna com um sensor analógico LM35, detecta a abertura da tampa com uma chave fim de curso e atua sobre dois mecanismos no ATmega328P: o cooler DC 12 V (exaustor principal da malha PID) e o servomotor TowerPro MG996R 360° da tampa superior, que abre automaticamente em 3 passos calibrados quando o cooler atinge 70% (ou em falha térmica) e fecha passo a passo até o fim de curso quando o cooler cai para 55% ou menos, mantendo também ajuste manual pelo dashboard e pelo encoder.

## 2. Diagrama do sistema

```mermaid
flowchart LR
    LM35["LM35 (A0)\nVref interna 1,1 V"] --> AVR["ATmega328P\nC bare metal\nPID + Scheduler 1 ms"]
    SW["Fim de curso KW4-3Z-3 (A1)"] --> AVR
    ENC["Encoder rotativo (D2, D3, D4)"] --> AVR
    AVR -->|"I2C 100 kHz (A4/A5)"| LCD["LCD 16x2 HD44780\nmochila PCF8574"]
    AVR -->|"PWM 25 kHz (D10 / Timer1)"| FAN["Cooler 12 V 4 fios\nDelta QUR0812SH"]
    FAN -->|"tacômetro (D9)"| AVR
    AVR -->|"PWM 50 Hz (D11 / Timer2)\nabertura PID + passos"| SERVO["Servo MG996R 360°\ntampa superior"]
    LAMP["Lâmpada halógena 60 W\nsempre ligada (fonte isolada)"] -.->|"calor"| LM35
    AVR <-->|"UART 38400 bps\nDivisor 1k/2,2k no TX"| ESP["ESP32\nWi-Fi + MQTT"]
    ESP <-->|"TCP 1883"| BROKER["Broker MQTT\nbroker.emqx.io"]
    BROKER <-->|"WSS 8084"| WEB["Dashboard Web\ndocs/index.html"]
```

### Lista de componentes

| Componente | Função no sistema | Interface / Alimentação |
|---|---|---|
| Arduino Uno R3 (ATmega328P, 16 MHz) | Controlador PID bare metal e interface local | 5,0 V da fonte no trilho inferior da protoboard (ou USB na bancada) |
| ESP32 NodeMCU ESP-32S v1.1 (38 pinos) | Gateway UART para Wi-Fi e MQTT | Pino `5V` / 3,3 V lógico; UART2 em `P16`/`P17` |
| LM35 | Sensor analógico de temperatura (10 mV/°C) | ADC0 (`A0`), Vref interna 1,1 V, pull-down de 100 kΩ e GND dedicado |
| Chave fim de curso KW4-3Z-3 | Detecção de tampa aberta | `A1` (`INPUT_PULLUP`), COM no GND e NC em `A1` |
| LCD 1602A (HD44780) com mochila I2C PCF8574 | Exibição de temperatura, erro, menu PID e passos do servo | I2C bare metal (TWI) a 100 kHz em `A4` (SDA) e `A5` (SCL), endereço detectado no boot |
| Encoder rotativo KY-040 com botão | Navegação, sintonia local e passos do servo | `D2` (`INT0`), `D3` (`INT1`), `D4` (botão), pino `+` em 5 V |
| Cooler Delta QUR0812SH (Dell DW014) | Exaustor de 4 fios, 12 V / 0,50 A, com driver interno | 12,0 V direto da fonte; PWM em `D10` via 200 Ω e tacômetro em `D9` via 1 kΩ |
| Servo TowerPro MG996R 360° | Abre a tampa superior empurrando-a por baixo (a gravidade fecha) | 6,0 V / 2,5 A direto da fonte; sinal em `D11` via 330 Ω |
| Lâmpada halógena 60 W | Carga térmica constante (perturbação, fora da malha) | Fontes isoladas (no laboratório, 4 canais de 0 a 30 V em série), sem GND comum com as placas |
| Fonte de bancada de 3 canais | 12,0 V para o cooler, 6,0 V para o servo e 5,0 V para Uno, ESP32 e LCD | Terra em estrela nos três bornes negativos da fonte |

### Cuidados de interface elétrica

O ATmega328P opera em 5 V e o ESP32 opera em 3,3 V. A linha TX do Uno (`D1`) passa por um divisor resistivo de 1 kΩ e 2,2 kΩ antes de entrar no RX2 do ESP32 (`GPIO16`), limitando o sinal a cerca de 3,4 V, dentro do limite de 3,6 V dos pinos do ESP32. No sentido oposto, os 3,3 V do TX2 do ESP32 (`GPIO17`) superam o limiar lógico alto do ATmega328P (`0,6 * 5 V = 3,0 V`) e entram direto em `D0`.

O cooler é um modelo de processador de 4 fios, com driver interno: a alimentação de 12 V fica sempre ligada e a velocidade é ditada por um sinal lógico de PWM a 25 kHz, a frequência do padrão de coolers de 4 fios, fora da faixa audível. Por isso não há transistor de potência nem diodo de roda livre no circuito. O PWM sai do `OC1B` (`D10`) e o tacômetro (coletor aberto, 2 pulsos por volta) entra em `D9` com o pull-up interno do ATmega; os dois passam por resistores em série que protegem o Uno. Como o fio de PWM do cooler tem um pull-up interno de poucos kΩ, o resistor em série do PWM é de 200 Ω (dois de 100 Ω), baixo o bastante para manter o nível baixo dentro do padrão de coolers de 4 fios (abaixo de 0,8 V); o tacômetro usa 1 kΩ. O LM35 tem GND dedicado ao segundo pino GND do Uno, separado do retorno de corrente do cooler.

O servo MG996R 360° tem alimentação própria de 6,0 V, direto da fonte, e só o sinal passa pelo Uno, com 330 Ω em série. O negativo dessa fonte precisa estar unido ao GND do Uno na estrela de terra: sem a referência comum, o servo não reconhece os pulsos.

## 3. Lógica de controle

### Escalonador cooperativo (Time-Triggered Scheduler)

O firmware do ATmega328P usa o Timer0 em modo CTC (`OCR0A = 249`, prescaler 64) para gerar um tick fixo de 1 ms. A interrupção incrementa o contador de ticks e confirma os pulsos do tacômetro que permanecem em nível baixo por pelo menos 1 a 2 ms; o laço principal despacha seis tarefas periódicas com fases defasadas para evitar picos de carga:

- Leitura de entradas (`10 ms`): debounce do botão do encoder (distingue clique curto e pressão longa de 800 ms) e da chave fim de curso.
- Servo da tampa (`20 ms`, um quadro de 50 Hz): executa a fila de passos do servo (automáticos do PID e manuais).
- Malha de controle PID (`100 ms`, 10 Hz): leitura da temperatura (média de 16 amostras do ADC0), cálculo do PID, supervisão de segurança e atualização do cooler.
- Atualização do LCD (`200 ms`, 5 Hz): reescreve apenas as linhas que mudaram, evitando cintilação.
- Telemetria serial (`500 ms`, 2 Hz): envia o frame ASCII de 18 campos com checksum XOR ao ESP32 (também enviado na hora após cada comando).
- Monitor do cooler (`1 s`): converte os pulsos do tacômetro em rpm.

### Controlador PID para refrigeração

Como o sistema atua resfriando a câmara, o erro é definido como:

```text
e(t) = T(t) - Setpoint
```

Quando a temperatura interna ultrapassa o setpoint, o erro é positivo e a ação de controle cresce de 0% a 100%, acelerando o cooler. A lei discreta executada a cada `dt = 0,1 s` calcula os três termos separadamente para exibição local e na nuvem:

- Proporcional: `P = Kp * e[k]`
- Integral: `I = Ki * integral`, com anti-windup condicional (a integração para quando a saída satura em 0% ou 100% no mesmo sentido do erro)
- Derivativo: `D = Kd * de_filtrado`, aplicando um filtro passa-baixa exponencial (`alpha = 0,30`) sobre `(e[k] - e[k-1]) / dt` para atenuar ruído de leitura

Para vencer a inércia inicial do cooler DC 12 V, qualquer comando diferente de zero mapeia linearmente a faixa de 1% a 100% para 20% a 100% de duty cycle no Timer1, enquanto 0% zera `OCR1B` completamente.

Quando a chave fim de curso indica tampa aberta, o evento é registrado no LCD e no dashboard. Como a lâmpada não é controlável, em caso de falha do sensor ou sobretemperatura (≥ 75 °C, limite da caixa de MDF), a proteção força o cooler a 100% e aciona o servo para abrir a tampa superior (+3 passos), maximizando a exaustão de calor.

### Servo da tampa integrado ao controle PID

O MG996R 360° é de rotação contínua e não tem potenciômetro interno de posição: o pulso escolhe apenas sentido e velocidade (1500 µs parado, 1360 µs para abrir e 1640 µs para fechar). Por isso o acionamento usa passos discretos de duração fixa (60 ms girando e 40 ms parado, cerca de 10° por passo), combinando automação acoplada ao PID com referência mecânica na chave fim de curso:

- Abertura automática: quando a saída do PID para o cooler atinge 70% ou mais (ou em falha térmica), o controlador executa exatamente 3 passos positivos (+30° estimados), curso calibrado na maquete para levantar a tampa e liberar o fim de curso (`door = 1`) sem forçar além do batente mecânico.
- Histerese: entre 55% e 70% de cooler, a tampa permanece no estado atual, evitando oscilações.
- Fechamento com parada pelo fim de curso: quando o cooler cai para 55% ou menos (sem falha), o controlador executa 1 passo negativo por vez (aguardando a pausa e o debounce de 30 ms entre passos) e interrompe imediatamente assim que a chave fim de curso fecha (`door = 0`), re-zerando o ângulo estimado em 0°. Uma trava máxima de 5 passos impede giro contínuo caso o fio do fim de curso se desconecte.
- Ajuste manual: as setas ← e → do dashboard ou o giro do encoder na tela `SERVO` continuam livres para mover a tampa manualmente em passos de ~10°.

## 4. Arquitetura do código-fonte

### ATmega328P (`firmware-atmega/`)

Todo o firmware foi escrito em C11 bare metal com `avr-gcc`, sem bibliotecas Arduino, ocupando 17.468 bytes de flash (53,3%), 1.170 bytes de SRAM (57,1%) e 19 bytes de EEPROM (1,9%). Os módulos ficam separados em `src/` e `include/`:

- `scheduler.c`: base de tempo de 1 ms no Timer0 e despacho cooperativo.
- `adc.c`: configuração do ADC com referência interna de 1,1 V (resolução de ~0,107 °C/step no LM35) e média de 16 leituras do `A0`, descartando a primeira conversão.
- `actuators.c`: Timer1 em Phase-Correct PWM de 25 kHz (modo 11, TOP = `OCR1A` = 320, saída em `OC1B`/`D10`) e leitura do tacômetro por `PCINT1` (`D9`) combinada ao tick de 1 ms do Timer0. Qualquer retorno a nível alto na `PCINT1` zera a janela de estabilidade, e o Timer0 só conta pulsos que permaneçam em nível baixo contínuo por 1 a 2 ms, rejeitando o acoplamento de 25 kHz do fio PWM. O Timer2, em CTC com tick de 4 µs, gera os pulsos de 50 Hz do servo em `PB3` (`D11`).
- `fan_monitor.c`: filtro de largura de pulso do tacômetro (`tach_filter`), conversão de pulsos em rpm a cada 1 s e aviso de cooler parado quando comandado com 30% ou mais e abaixo de 300 rpm por 3 s. É um aviso, não uma falha: a proteção final continua sendo a sobretemperatura.
- `servo_jog.c`: fila de passos do servo (duração fixa por passo, pausa entre passos, cancelamento de passos opostos e ângulo estimado de 0 a 359°) e máquina de estados do controle automático acoplado ao PID e ao fim de curso (`servo_jog_auto_update`).
- `encoder.c`: decodificação em quadratura via `INT0` e `INT1` usando tabela Gray code de 16 estados, imune a bounce mecânico.
- `lcd.c` e `menu.c`: driver HD44780 pela mochila I2C PCF8574, com TWI bare metal a 100 kHz em `A4`/`A5`, detecção do endereço no boot (`0x27`, `0x3F` ou varredura das faixas do PCF8574/PCF8574A, informado em `ACK,LCD_XX`) e cache de linha. O menu rotativo tem telas de status, termos P/I/D, edição de Setpoint, Kp, Ki, Kd e modo de simulação, e a tela `SERVO`, em que cada clique do encoder vira um passo do servo. O clique curto entra e sai da edição (ou avança nas telas sem edição), e a pressão longa de 800 ms sempre vai para a próxima tela, saindo da edição. O encoder não grava na EEPROM.
- `eeprom_cfg.c`: gravação de ganhos e setpoint na EEPROM interna com palavra mágica (`0xCA3C`) e checksum XOR, acionada só pelo comando `SAVE` (botão `Salvar EEPROM` do dashboard).
- `uart.c` e `protocol.c`: USART0 a 38400 bps (`U2X0 = 1`, erro de 0,16% a 16 MHz) com buffers circulares em interrupção e frames ASCII com checksum XOR no formato `*XX`.
- `safety.c`: supervisão de segurança independente do PID. Leituras fora da faixa física do LM35 (< 5 °C ou > 105 °C) por 300 ms indicam sensor aberto, em curto ou saturado (com pull-down de 100 kΩ em `A0`, fio solto lê 0 V). Temperatura ≥ 75 °C por 300 ms indica sobretemperatura, liberada abaixo de 70 °C. Em ambos os casos o PID fica em espera, o cooler vai a 100% e a tampa superior é aberta em 3 passos. O código de falha segue como 14º campo da telemetria, e um watchdog de 500 ms reinicia o chip se o laço principal travar.
- `plant_sim.c`: modelo térmico de 1ª ordem com a lâmpada sempre ligada (cooler desligado: ~46 °C; cooler a 100%: ~28 °C, com ambiente de 25 °C) selecionável em tempo real (`SIM=1`) para validar a malha fechada na bancada antes da montagem da maquete.

### ESP32 (`firmware-esp32/camara_esp32/`)

O ESP32 usa `Serial2` (`GPIO16/17`, 38400 bps) para trocar frames com o ATmega328P e `PubSubClient` + `ArduinoJson` para publicar telemetria JSON no tópico `semb2026/camara-termica-roxo-rezende/telemetry` e receber ajustes remotos em `semb2026/camara-termica-roxo-rezende/cmd` (setpoint, ganhos, modo de simulação e `{"servo_step": n}`, repassado ao ATmega como `SET,SERVO_STEP,n`). Um LWT (Last Will and Testament) mantém o estado `online` ou `offline` em `.../status`.

As credenciais de Wi-Fi e o endereço do broker ficam gravados na NVS via `Preferences` e podem ser trocados pela serial USB sem recompilar o firmware, tanto para redes WPA2-PSK (`WIFI,<ssid>,<senha>`) quanto para WPA2-Enterprise PEAP (`WIFI_ENT,<ssid>,<usuario>,<senha>`, como a rede `eduroam` da UFES).

### Interface gráfica em nuvem (`docs/index.html`)

O dashboard é uma página HTML/JS única que conecta direto ao broker MQTT por WebSocket seguro (`wss://broker.emqx.io:8084/mqtt`) usando MQTT.js e Chart.js. Exibe em tempo real a temperatura do LM35, o erro do controlador, os três termos do PID (`Kp*e`, `Ki*integral(e)`, `Kd*de/dt`), a saída e a rotação do cooler, o estado da tampa e da segurança e o ângulo estimado do servo num mostrador circular. Tem campos para alterar Setpoint, `Kp`, `Ki` e `Kd` direto da página, e as setas ← e → do teclado (ou dois botões) enviam um passo do servo a cada toque, sem botão de confirmar.

### Código-fonte e acesso público

Todo o código-fonte, os testes unitários e os arquivos de hardware estão versionados no repositório público:

| Artefato | Caminho no repositório |
|---|---|
| Repositório completo | https://github.com/leonardovrezende/camara-termica-iot |
| Firmware ATmega328P (C11 bare metal) | `firmware-atmega/src/` e `firmware-atmega/include/` |
| Testes unitários (host) | `firmware-atmega/tests/test_core.c` |
| Firmware ESP32 (Arduino / MQTT) | `firmware-esp32/camara_esp32/camara_esp32.ino` |
| Dashboard web publicado | https://leonardovrezende.github.io/camara-termica-iot/ (`docs/index.html`) |
| Esquemático KiCad 10 e lista de materiais | `hardware/kicad/esquematico.pdf` e `hardware/kicad/bom.csv` |

## 5. Montagem física

A montagem usa uma única protoboard de 840 pontos e segue os guias de `hardware/montagem/`, gerados por `montagem.py`: `pet-delta.svg` para a bancada do PET e `lab-completo.svg` para a maquete completa no laboratório, com as fontes Keithley e a lâmpada. O esquemático elétrico oficial e a lista de materiais estão em `hardware/kicad/`.

### Alimentação e terra

- Os atuadores recebem potência direto da fonte, sem passar pela protoboard: 12,0 V para o cooler e 6,0 V para o servo MG996R. O terceiro canal, de 5,0 V, alimenta Uno, ESP32 e LCD pelo trilho inferior direito da protoboard; o trilho superior fica livre.
- O terra é em estrela: os três bornes negativos da fonte são unidos na própria fonte (na fonte do PET, os bornes amarelos `GND` são terra de chassi e não são usados). O negativo da fonte do servo precisa estar nessa estrela, pois sem referência comum com o Uno o servo não reconhece os pulsos.
- Os 5 V da fonte são desligados antes de plugar o cabo USB no Uno ou no ESP32.
- A lâmpada halógena fica em fontes isoladas (no laboratório, os 4 canais de 0 a 30 V das Keithley 2 e 3 em série), sem GND comum com as placas.

### Ligações de sinal

| Ligação | Montagem |
|---|---|
| LM35 → `A0` | Saída direto no `A0`, pull-down de 100 kΩ e GND dedicado ao 2º pino GND do Uno |
| Fim de curso KW4-3Z-3 → `A1` | `COM` no GND e `NC` em `A1` (pull-up interno; `LOW` = tampa aberta) |
| Encoder KY-040 → `D2`, `D3`, `D4` | `CLK`, `DT` e `SW`; o pino `+` vai a 5 V para alimentar os pull-ups da placa |
| LCD I2C → `A4`, `A5` | `SDA` e `SCL` da mochila PCF8574, com 5 V e GND do trilho inferior |
| Cooler → `D10`, `D9` | PWM por 2×100 Ω em série e tacômetro por 1 kΩ; 12 V e GND direto da fonte |
| Servo MG996R → `D11` | Fio laranja por 330 Ω; vermelho e marrom direto na fonte de 6 V |
| UART Uno ↔ ESP32 | `D1` → divisor 1 kΩ / 2,2 kΩ → `P16` (RX2); `P17` (TX2) → `D0` direto; GND comum |

Pinagem do cooler Delta QUR0812SH (conector Dell de 5 pinos):

| Pino | Cor | Destino |
|---|---|---|
| Pino 1 | Amarelo | 1 kΩ → `D9` (tacômetro) |
| Pino 2 | Vermelho | +12 V da fonte |
| Pino 3 | Preto | GND da fonte de 12 V |
| Pino 4 | Azul | 2×100 Ω → `D10` (PWM) |
| Pino 5 | Vazio | Chave mecânica |

### Mecânica da tampa

O servo fica sob a tampa superior e a empurra por baixo; a gravidade a fecha. Na maquete física, o curso útil calibrado foi de 3 passos positivos (60 ms a 1360 µs cada), suficientes para levantar a tampa e liberar a chave fim de curso sem forçar o mecanismo; no fechamento, a chave interrompe o movimento assim que a tampa encosta e re-zera a referência em 0°.

### Gravação com a maquete montada

Como `D0` e `D1` são compartilhados com o conversor USB-serial do Uno, o TX2 do ESP32 ligado em `D0` impede a sincronia do bootloader durante a gravação. Antes de gravar o Uno, solta-se o fio de `D0`; com o ESP32 também na USB, a alternativa é mantê-lo em reset pela linha RTS do conversor USB durante a gravação, o que deixa o TX2 em alta impedância.

## 6. Testes e conclusões

### Testes unitários (host)

A lógica independente de registradores (`pid.c`, `protocol.c`, `plant_sim.c`, `menu.c`, `safety.c`, `servo_jog.c` e `fan_monitor.c`) foi compilada com `gcc` e validada por quatorze suítes em `firmware-atmega/tests/test_core.c`:

1. Direção de atuação e cálculo dos termos P, I e D no resfriamento.
2. Bloqueio de windup integral sob saturação prolongada em 100%.
3. Convergência da malha fechada em 120 s simulados (erro final inferior a 0,5 °C).
4. Parser e validação de checksum XOR: aceitação de comandos válidos (incluindo `SET,SERVO_STEP` com sinal), rejeição de frames corrompidos e de comandos removidos, frame de 18 campos e ausência de formatação `-0.00`.
5. Navegação, edição e formatação exata de 16 colunas no menu do LCD, incluindo os alertas de segurança e a pressão longa que sempre avança de tela (sem gravar na EEPROM).
6. Detecção de falha do LM35 com confirmação de 300 ms e recuperação só após 1 s de leituras válidas.
7. Sobretemperatura com histerese (dispara em 75 °C, libera em 70 °C).
8. Comando final do cooler: saída do PID limitada a 0 a 100% e ventilação máxima com qualquer falha.
9. Planta simulada com a lâmpada sempre ligada: aquece sem cooler, resfria perto do ambiente com cooler a 100% e perde mais calor com a porta aberta.
10. Monitor do cooler: conversão de pulsos do tacômetro em rpm e aviso de cooler parado só depois do tempo de partida, sem alarme com comando baixo.
11. Tela `SERVO` do encoder: navegar não move o servo, cada clique em edição vira um passo com o mesmo sentido e as linhas mostram o ângulo estimado e a fila.
12. Passos do servo: duração exata de cada passo, pausa entre passos seguidos, ângulo com volta em 360°, cancelamento de passos opostos, limite da fila e volta completa com 36 passos.
13. Filtro do tacômetro contra acoplamento de 25 kHz: zero pulsos falsos sob glitches curtos sincronizados com o tick de 1 ms, contagem exata em 4.285 rpm mesmo com ruído na metade alta e proteção contra pino travado em nível baixo.
14. Controle automático do servo acoplado ao PID e à segurança: abertura em 3 passos a partir de 70% de cooler ou falha térmica, histerese entre 55% e 70%, fechamento passo a passo com parada e re-zeragem no fim de curso (`door = 0`), trava de segurança de 5 passos e reabertura segura sem ultrapassar o curso máximo.

O firmware completo (`.elf`) também foi executado no emulador `simavr` com tensões injetadas em `ADC0`: 300 mV (29,97 °C, operação normal), 0 V (`fault=1` em menos de 1 s), retorno a 300 mV (recuperação após 1 s), 800 mV (`fault=2`) e 690 mV (liberação pela histerese), sem nenhum reset do watchdog ao longo de 12 s simulados. Um segundo cenário injetou pulsos no `D9` a 80 bordas por segundo, lidos como 2400 rpm, e, ao cortá-los com o cooler a 100%, o aviso de cooler parado apareceu 3 s depois. Os registradores do Timer1 confirmaram TOP = 320 e `OCR1B` = 121 (25 kHz com 37,8% de duty para um comando de 23%). No mesmo emulador, um cenário do servo confirmou um passo positivo como 60 ms de pulsos de 1360 µs, dois passos negativos como 60 ms de 1640 µs, 40 ms parado e mais 60 ms, o ângulo estimado indo de 10° a 350°, a sequência rápida +1, +1, −1 executada como um único passo e o comando antigo `SET,SERVO,50` recusado (`ERR,BAD_CMD`).

### Testes de integração nas placas físicas (Uno + ESP32 + MQTT + fonte de bancada)

Com o Arduino Uno e o ESP32 ligados na protoboard definitiva e o sistema conectado ao broker público `broker.emqx.io`, os periféricos e os atuadores foram validados ponta a ponta.

No boot, o ATmega328P respondeu `ACK,BOOT_OK`, detectou a mochila I2C do LCD no endereço `0x27` (`ACK,LCD_27`), leu o LM35 em `A0` de forma estável (`fault=0`) e alternou a leitura da chave fim de curso em `A1` entre tampa aberta (`door=1`) e fechada (`door=0`), sem nenhum disparo do watchdog. Pelo enlace serial físico UART2 (`D0/D1` via divisor 1 kΩ / 2,2 kΩ para `P16/P17`), o comando `PING_ATMEGA` enviado ao ESP32 retornou `[ATMEGA] ACK,PONG`, e os frames de telemetria de 18 campos chegaram ao ESP32 sem perda de checksum.

Com o ESP32 conectado ao Wi-Fi (RSSI entre -42 e -53 dBm) e ao broker MQTT (`status: online`), os comandos remotos em `.../cmd` foram confirmados na telemetria de retorno:

- Passos manuais do servo (`{"servo_step": 1}` e `-1`), levando `servo_deg` de `0°` a `10°` e de volta a `0°`.
- Atualização simultânea das constantes (`Kp=15`, `Ki=1,25`, `Kd=3,5`, `SP=28`).
- Fechamento da malha PID em modo simulação (`sim=1`, `SP=22 °C`), gerando `P=66,37`, `I=2,72`, `D=8,64` e cooler em `78%`.
- Zeragem do termo integral (`{"reset_i": true}`, levando `I` a `0`) e alternância da porta simulada (`door=1` e `0`).

Com a fonte de bancada ligada nos atuadores (12 V no cooler Delta 80 mm e 6 V no servo MG996R, com terra em estrela nos bornes negativos), a varredura de PWM do cooler confirmou resposta monotônica do tacômetro filtrado e estabilidade total do sensor de temperatura:

| Comando PID do cooler | Rotação medida (tacômetro em `D9`) | Leitura do LM35 (`A0`) |
|---|---|---|
| 0% | 0 rpm | 23,10 °C |
| 37% (PWM 25 kHz) | 2.610 a 2.760 rpm | 23,10 °C |
| 66% (PWM 25 kHz) | 3.000 a 3.150 rpm | 22,99 °C |
| 100% | 3.960 a 4.050 rpm | 22,88 °C |

A variação total do LM35 entre cooler desligado e cooler em 100% ficou em 0,22 °C (cerca de dois passos do ADC), confirmando a eficácia do terra em estrela e do retorno dedicado do sensor.

Na mesma bancada, o ciclo automático completo do servo da tampa acoplado ao PID foi validado na maquete real: partindo da tampa fechada (`door = 0`, `servo_deg = 0°`, `cooler = 0%`), reduzir o setpoint para 18 °C levou o cooler a 100% (4.020 rpm) e acionou automaticamente 3 passos de abertura (`servo_deg = 30°`), levantando a tampa e liberando o fim de curso (`door = 1`). Ao retornar o setpoint para 30 °C (`cooler = 0%`), o controlador fechou a tampa passo a passo (`30° → 20° → 10° → 0°`) e interrompeu o movimento imediatamente quando o fim de curso voltou a fechar (`door = 0`), re-zerando a referência mecânica em 0° com o LM35 estável entre 23,20 °C e 23,31 °C durante todo o ciclo.

O esquemático `hardware/kicad/camara-termica.kicad_sch` também foi verificado pelo `kicad-cli sch erc` com 0 erros e 0 avisos (esquemático incluído em anexo neste relatório). Na apresentação em laboratório, o sistema operou completo com a câmara de MDF, as fontes Keithley, a lâmpada halógena de 60 W, o cooler, o servo da tampa e o dashboard em tempo real, registrado no vídeo entregue junto a este relatório.

### Conclusões

A divisão de responsabilidades entre o ATmega328P bare metal e o ESP32 permitiu isolar o laço determinístico de controle da pilha de rede Wi-Fi/MQTT. A arquitetura baseada em escalonador cooperativo de 1 ms, PWM por hardware sem conflito de timers e protocolo serial com checksum simplificou os testes unitários no host e a validação ponta a ponta na maquete física. A combinação de passos calibrados no servo de rotação contínua com parada real pelo fim de curso eliminou a perda de referência mecânica e integrou a tampa à malha PID, enquanto a potência direta nos atuadores e o terra em estrela mantiveram a leitura do LM35 estável mesmo com o cooler a 4.000 rpm.
