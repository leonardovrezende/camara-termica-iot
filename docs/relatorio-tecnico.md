# Relatório Técnico: Câmara Térmica IoT com Controle PID

Disciplina: Sistemas Embarcados I (ELE15942), 2026/2  
Equipe: Leonardo Rezende, Leonardo Roxo  
Entrega: 16/12/2026

## 1. Objetivo do projeto

Este projeto implementa uma câmara térmica em escala reduzida para simular a refrigeração de um rack de servidores com controle em malha fechada. Em racks reais, a carga térmica varia ao longo do tempo e sistemas liga/desliga desperdiçam energia além de provocar oscilações de temperatura. A proposta substitui o acionamento binário por um controlador PID rodando em C bare metal no ATmega328P, combinado a um ESP32 que envia telemetria e recebe ajustes remotos em nuvem via MQTT.

A planta usa uma caixa de MDF de aproximadamente 30 x 20 x 20 cm com porta articulada. Uma lâmpada halógena de 60 W, sempre ligada num canal próprio da fonte DC, simula o calor dissipado pelos servidores. Na bancada, com 30,7 V, ela consome cerca de 0,23 A (~7 W). A carga térmica não é controlada pelo sistema, como num rack real em que a dissipação dos servidores é uma perturbação. O sistema mede a temperatura interna com um sensor analógico LM35, detecta a abertura da tampa com uma chave fim de curso e tem dois atuadores. O cooler DC 12 V (exaustor) é o atuador da malha PID. O servomotor TowerPro MG996R 360° empurra a tampa superior por baixo e é movido só por comando manual, em passos de cerca de 10°.

## 2. Diagrama do sistema

```mermaid
flowchart LR
    LM35["LM35 (A0)\nVref interna 1,1 V"] --> AVR["ATmega328P\nC bare metal\nPID + Scheduler 1 ms"]
    SW["Fim de curso KW4-3Z-3 (A1)"] --> AVR
    ENC["Encoder rotativo (D2, D3, D4)"] --> AVR
    AVR -->|"I2C 100 kHz (A4/A5)"| LCD["LCD 16x2 HD44780\nmochila PCF8574"]
    AVR -->|"PWM 25 kHz (D10 / Timer1)"| FAN["Cooler 12 V 4 fios\nDelta QUR0812SH"]
    FAN -->|"tacômetro (D9)"| AVR
    AVR -->|"PWM 50 Hz (D11 / Timer2)\npassos manuais"| SERVO["Servo MG996R 360°\ntampa superior"]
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
| Lâmpada halógena 60 W | Carga térmica constante (perturbação, fora da malha) | Fontes isoladas (no laboratório, 4 canais de 0–30 V em série); na bancada, 30,7 V e ~0,23 A |
| Fonte de bancada de 3 canais | 12,0 V para o cooler, 6,0 V para o servo e 5,0 V para Uno, ESP32 e LCD | Terra em estrela nos três bornes negativos da fonte |

### Cuidados de interface elétrica

O ATmega328P opera em 5 V e o ESP32 opera em 3,3 V. A linha TX do Uno (`D1`) passa por um divisor resistivo de 1 kΩ e 2,2 kΩ antes de entrar no RX2 do ESP32 (`GPIO16`), limitando o sinal a cerca de 3,4 V, dentro do limite de 3,6 V dos pinos do ESP32. No sentido oposto, os 3,3 V do TX2 do ESP32 (`GPIO17`) superam o limiar lógico alto do ATmega328P (`0,6 * 5 V = 3,0 V`) e entram direto em `D0`.

O cooler é um modelo de processador de 4 fios, com driver interno: a alimentação de 12 V fica sempre ligada e a velocidade é ditada por um sinal lógico de PWM a 25 kHz, a frequência do padrão de coolers de 4 fios, fora da faixa audível. Por isso não há transistor de potência nem diodo de roda livre no circuito. O PWM sai do `OC1B` (`D10`) e o tacômetro (coletor aberto, 2 pulsos por volta) entra em `D9` com o pull-up interno do ATmega; os dois passam por resistores em série que protegem o Uno. Antes de ligar os fios ao Uno, as tensões foram conferidas com um voltímetro bare metal no próprio ATmega (divisor 100 kΩ/100 kΩ no `A3`, sem multímetro). O amarelo ficou em 0,03 V, e o azul em 5,6 V em aberto e 1,43 V com uma carga de 1 kΩ. Isso revela um pull-up interno de ~2,9 kΩ para 5,6 V. Por isso o resistor do PWM é de 200 Ω (dois de 100 Ω em série), e não de 1 kΩ: o nível baixo no fio azul fica em ~0,36 V, abaixo dos 0,8 V do padrão de coolers de 4 fios, e a corrente injetada no `D10` durante o reset (pino em alta impedância) fica em ~0,08 mA. A mesma medição mostrou que, com PWM em 0%, o cooler não para e gira na rotação mínima. O tacômetro mantém 1 kΩ. Na bancada, já com a malha fechada, o tacômetro leu ~820 rpm com PWM em 0% e ~3.850 rpm em 100% (subida em cerca de 8 s, comandada por MQTT com setpoint de 20 °C). Nesse ensaio, feito ainda com dois LM35 lado a lado, as leituras ficaram a até 0,5 °C uma da outra e não variaram com o cooler, o que confirma que a corrente de 0,5 A do cooler não contamina o terra do sensor. A versão final usa um único LM35, com GND dedicado ao segundo pino GND do Uno.

O servo MG996R 360° tem alimentação própria de 6,0 V, direto da fonte, e só o sinal passa pelo Uno, com 330 Ω em série. O negativo dessa fonte precisa estar unido ao GND do Uno na estrela de terra: sem a referência comum, o servo não reconhece os pulsos.

## 3. Lógica de controle

### Escalonador cooperativo (Time-Triggered Scheduler)

O firmware do ATmega328P usa o Timer0 em modo CTC (`OCR0A = 249`, prescaler 64) para gerar um tick fixo de 1 ms. A interrupção incrementa o contador de ticks e desconta o holdoff do tacômetro; o laço principal despacha seis tarefas periódicas com fases defasadas para evitar picos de carga:

- Leitura de entradas (`10 ms`): debounce do botão do encoder (distingue clique curto e pressão longa de 800 ms) e da chave fim de curso.
- Servo da tampa (`20 ms`, um quadro de 50 Hz): executa a fila de passos manuais.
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

Quando a chave fim de curso indica tampa aberta, o evento é registrado no LCD e no dashboard. Como a lâmpada não é controlável, a única ação de segurança é a ventilação: com falha do sensor ou sobretemperatura (≥ 75 °C, limite da caixa de MDF), o cooler é forçado a 100%. O servo não participa da segurança.

### Servo da tampa em passos manuais

O MG996R 360° é de rotação contínua e não tem realimentação de posição: o pulso escolhe apenas o sentido e a velocidade (1500 µs parado, 1360 µs num sentido e 1640 µs no outro). Por isso a tampa é comandada em passos. Cada passo gira 60 ms (três quadros de 50 Hz) no sentido pedido e depois fica 40 ms parado, para que todo passo parta do repouso e gire o mesmo ângulo, nominalmente 10°. Os passos vêm das setas ← e → do teclado no dashboard, enviados a cada toque, ou do giro do encoder na tela `SERVO`, um passo por clique no mesmo sentido. Passos opostos ainda na fila se cancelam, e a fila é limitada a 36 passos (uma volta) em cada sentido. O ângulo exibido é só a soma dos passos executados, uma estimativa que começa em 0° no boot.

## 4. Arquitetura do código-fonte

### ATmega328P (`firmware-atmega/`)

Todo o firmware foi escrito em C11 bare metal com `avr-gcc`, sem bibliotecas Arduino, ocupando 17.208 bytes de flash (52,5%) e 1.166 bytes de SRAM (56,9%). Os módulos ficam separados em `src/` e `include/`:

- `scheduler.c`: base de tempo de 1 ms no Timer0 e despacho cooperativo.
- `adc.c`: configuração do ADC com referência interna de 1,1 V (resolução de ~0,107 °C/step no LM35) e média de 16 leituras do `A0`, descartando a primeira conversão.
- `actuators.c`: Timer1 em Phase-Correct PWM de 25 kHz (modo 11, TOP = `OCR1A` = 320, saída em `OC1B`/`D10`) e contagem de pulsos do tacômetro por interrupção de mudança de nível (`PCINT1`/`D9`). O tacômetro conta a borda de descida e ignora novas bordas por 2 ms (holdoff descontado no tick do Timer0), o que rejeita o ruído de 25 kHz acoplado no fio. O Timer2, em CTC com tick de 4 µs, gera os pulsos de 50 Hz do servo em `PB3` (`D11`).
- `fan_monitor.c`: converte os pulsos do tacômetro em rpm a cada 1 s e sinaliza cooler parado quando ele é comandado com 30% ou mais e fica abaixo de 300 rpm por 3 s. É um aviso, não uma falha: a proteção final continua sendo a sobretemperatura.
- `servo_jog.c`: fila de passos manuais do servo, com duração fixa por passo, pausa entre passos, cancelamento de passos opostos e ângulo estimado (0 a 359°).
- `encoder.c`: decodificação em quadratura via `INT0` e `INT1` usando tabela Gray code de 16 estados, imune a bounce mecânico.
- `lcd.c` e `menu.c`: driver HD44780 pela mochila I2C PCF8574, com TWI bare metal a 100 kHz em `A4`/`A5`, detecção do endereço no boot (`0x27`, `0x3F` ou varredura das faixas do PCF8574/PCF8574A, informado em `ACK,LCD_XX`) e cache de linha. O menu rotativo tem telas de status, termos P/I/D, edição de Setpoint, Kp, Ki, Kd e modo de simulação, e a tela `SERVO`, em que cada clique do encoder vira um passo do servo. O clique curto entra e sai da edição (ou avança nas telas sem edição), e a pressão longa de 800 ms sempre vai para a próxima tela, saindo da edição. O encoder não grava na EEPROM.
- `eeprom_cfg.c`: gravação de ganhos e setpoint na EEPROM interna com palavra mágica (`0xCA3C`) e checksum XOR, acionada só pelo comando `SAVE` (botão `Salvar EEPROM` do dashboard).
- `uart.c` e `protocol.c`: USART0 a 38400 bps (`U2X0 = 1`, erro de 0,16% a 16 MHz) com buffers circulares em interrupção e frames ASCII com checksum XOR no formato `*XX`.
- `safety.c`: supervisão de segurança independente do PID. Leituras fora da faixa física do LM35 (< 5 °C ou > 105 °C) por 300 ms indicam sensor aberto, em curto ou saturado (com pull-down de 100 kΩ em `A0`, fio solto lê 0 V). Temperatura ≥ 75 °C por 300 ms indica sobretemperatura, liberada abaixo de 70 °C. Em ambos os casos o PID fica em espera e o cooler vai a 100%; o servo não é acionado pela segurança. O código de falha segue como 14º campo da telemetria, e um watchdog de 500 ms reinicia o chip se o laço principal travar.
- `plant_sim.c`: modelo térmico de 1ª ordem com a lâmpada sempre ligada (cooler desligado: ~46 °C; cooler a 100%: ~28 °C, com ambiente de 25 °C) selecionável em tempo real (`SIM=1`) para validar a malha fechada na bancada antes da montagem da maquete.

### ESP32 (`firmware-esp32/camara_esp32/`)

O ESP32 usa `Serial2` (`GPIO16/17`, 38400 bps) para trocar frames com o ATmega328P e `PubSubClient` + `ArduinoJson` para publicar telemetria JSON no tópico `semb2026/camara-termica-roxo-rezende/telemetry` e receber ajustes remotos em `semb2026/camara-termica-roxo-rezende/cmd` (setpoint, ganhos, modo de simulação e `{"servo_step": n}`, repassado ao ATmega como `SET,SERVO_STEP,n`). Um LWT (Last Will and Testament) mantém o estado `online` ou `offline` em `.../status`.

As credenciais de Wi-Fi e o endereço do broker ficam gravados na NVS via `Preferences` e podem ser trocados pela serial USB sem recompilar o firmware, tanto para redes WPA2-PSK (`WIFI,<ssid>,<senha>`) quanto para WPA2-Enterprise PEAP (`WIFI_ENT,<ssid>,<usuario>,<senha>`, como a rede `eduroam` da UFES).

### Interface gráfica em nuvem (`docs/index.html`)

O dashboard é uma página HTML/JS única que conecta direto ao broker MQTT por WebSocket seguro (`wss://broker.emqx.io:8084/mqtt`) usando MQTT.js e Chart.js. Exibe em tempo real a temperatura do LM35, o erro do controlador, os três termos do PID (`Kp*e`, `Ki*integral(e)`, `Kd*de/dt`), a saída e a rotação do cooler, o estado da tampa e da segurança e o ângulo estimado do servo num mostrador circular. Tem campos para alterar Setpoint, `Kp`, `Ki` e `Kd` direto da página, e as setas ← e → do teclado (ou dois botões) enviam um passo do servo a cada toque, sem botão de confirmar.

## 5. Testes realizados e conclusões

### Testes unitários (host)

A lógica independente de registradores (`pid.c`, `protocol.c`, `plant_sim.c`, `menu.c`, `safety.c`, `servo_jog.c` e `fan_monitor.c`) foi compilada com `gcc` e validada por doze suítes em `firmware-atmega/tests/test_core.c`:

1. Direção de atuação e cálculo dos termos P, I e D no resfriamento.
2. Bloqueio de windup integral sob saturação prolongada em 100%.
3. Convergência da malha fechada em 120 s simulados (erro final inferior a 0,5 °C).
4. Parser e validação de checksum XOR: aceitação de comandos válidos (incluindo `SET,SERVO_STEP` com sinal), rejeição de frames corrompidos e de comandos removidos, frame de 18 campos e ausência de formatação `-0.00`.
5. Navegação, edição e formatação exata de 16 colunas no menu do LCD, incluindo os alertas de segurança e a pressão longa que sempre avança de tela (sem gravar na EEPROM).
6. Detecção de falha do LM35 com confirmação de 300 ms e recuperação só após 1 s de leituras válidas.
7. Sobretemperatura com histerese (dispara em 75 °C, libera em 70 °C).
8. Comando final do cooler: saída do PID limitada a 0–100% e ventilação máxima com qualquer falha.
9. Planta simulada com a lâmpada sempre ligada: aquece sem cooler, resfria perto do ambiente com cooler a 100% e perde mais calor com a porta aberta.
10. Monitor do cooler: conversão de pulsos do tacômetro em rpm e aviso de cooler parado só depois do tempo de partida, sem alarme com comando baixo.
11. Tela `SERVO` do encoder: navegar não move o servo, cada clique em edição vira um passo com o mesmo sentido e as linhas mostram o ângulo estimado e a fila.
12. Passos do servo: duração exata de cada passo, pausa entre passos seguidos, ângulo com volta em 360°, cancelamento de passos opostos, limite da fila e volta completa com 36 passos.

O firmware completo (`.elf`) também foi executado no emulador `simavr` com tensões injetadas em `ADC0`: 300 mV (29,97 °C, operação normal), 0 V (`fault=1` em menos de 1 s), retorno a 300 mV (recuperação após 1 s), 800 mV (`fault=2`) e 690 mV (liberação pela histerese), sem nenhum reset do watchdog ao longo de 12 s simulados. Um segundo cenário injetou pulsos no `D9` a 80 bordas por segundo, lidos como 2400 rpm, e, ao cortá-los com o cooler a 100%, o aviso de cooler parado apareceu 3 s depois. Os registradores do Timer1 confirmaram TOP = 320 e `OCR1B` = 121 (25 kHz com 37,8% de duty para um comando de 23%). Na versão final, um cenário do servo no mesmo emulador mostrou um passo positivo como 60 ms de pulsos de 1360 µs, dois passos negativos como 60 ms de 1640 µs, 40 ms parado e mais 60 ms, o ângulo estimado indo de 10° a 350°, a sequência rápida +1, +1, −1 executada como um único passo, o comando antigo `SET,SERVO,50` recusado (`ERR,BAD_CMD`) e a sobretemperatura levando o cooler a 100% sem mover o servo.

### Testes de integração no hardware real (bancada sem maquete)

Os resultados abaixo foram obtidos com uma versão anterior do firmware, que ainda controlava um aquecedor e um damper. Eles validam a malha PID, o protocolo e o anti-windup, mas a sintonia precisa ser repetida com a versão atual (cooler na malha e servo só manual). Os firmwares foram gravados no Arduino Uno (`/dev/ttyACM0`) e no ESP32-D0WD (`/dev/ttyACM1`), interligados via `tools/usb_bridge.py` com o ESP32 conectado ao Wi-Fi e ao broker público `broker.emqx.io`:

- Partindo de 26,08 °C com setpoint de 30,00 °C, carga térmica em 60% e ganhos `Kp = 12,0`, `Ki = 0,8`, `Kd = 4,0`, a temperatura atingiu pico de 33,19 °C e estabilizou exatamente em 30,00 °C (`erro = 0,00 °C`, `P = 0,00`, `I = 79,50`, `D = 0,00`, cooler em 80% e servo em 134°).
- Ao acionar a abertura simulada de porta pelo navegador (`{"door":1}`), o ATmega respondeu `ACK,DOOR`, zerou a carga térmica (`0%`) e abriu o damper para `165°`. Quando o cooler atingiu 0% com erro negativo (`-4,14 °C`), o termo integral manteve-se travado em `47,60`, confirmando o anti-windup em execução no chip.
- A alteração remota de `Kp` para `11,0` pela página web foi recebida pelo ESP32, validada por checksum no ATmega (`ACK,PID`) e refletida no termo proporcional já no ciclo seguinte (`-58,58` para `-54,07`).

### Testes da versão final na bancada (15 e 16/12/2026)

Com o Uno e o ESP32 ligados pelos fios da UART (`D1` → divisor → `P16` e `P17` → `D0`), o LM35 leu entre 22,9 °C e 23,1 °C em ambiente, e a telemetria chegou ao broker com os 18 campos. Comandos `{"servo_step": 3}` e `{"servo_step": -3}` publicados no tópico `.../cmd` foram executados pelo ATmega em menos de 1 s: o campo `servo_pend` foi a 3 (ou −3) e voltou a 0, e o ângulo estimado foi de 0° a 30° e de volta a 0°. O servo girou nos dois sentidos, confirmado visualmente. Na gravação do Uno com a maquete montada, o TX2 do ESP32 ligado em `D0` impede a sincronia do bootloader (`not in sync: resp=0x00`); basta soltar o fio de `D0` ou segurar o ESP32 em reset pela linha RTS do conversor USB durante a gravação.

### Testes na maquete física (preencher no laboratório)

- [PREENCHER NO LAB] Tensão e corrente do canal de lógica (`5,00 V`) e do canal da lâmpada (30,7 V, ~0,23 A medidos na bancada).
- [PREENCHER NO LAB] Calibração do LM35 contra termômetro de referência e validação do LCD 16x2 + encoder + fim de curso KW4-3Z-3.
- [PREENCHER NO LAB] Calibração do passo do servo: 36 passos devem dar uma volta; ajustar `SERVO_STEP_MS` (múltiplo de 20 ms) conforme o giro medido.
- [PREENCHER NO LAB] Curva de temperatura real com a lâmpada ligada na caixa de MDF, ganhos finais sintonizados (`Kp`, `Ki`, `Kd`) e fotos da montagem.

### Conclusões

A divisão de responsabilidades entre o ATmega328P bare metal e o ESP32 permitiu isolar o laço determinístico de controle da pilha de rede Wi-Fi/MQTT. A arquitetura baseada em escalonador cooperativo de 1 ms, PWM por hardware sem conflito de timers e protocolo serial com checksum simplificou tanto os testes unitários no host quanto a validação ponta a ponta na bancada. [COMPLETAR COM AS OBSERVAÇÕES FINAIS APÓS OS TESTES NA MAQUETE.]
