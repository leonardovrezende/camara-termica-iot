#ifndef CONFIG_H
#define CONFIG_H

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

/* ============================================================================
 * Mapa de Pinos — ATmega328P (Arduino Uno) — Câmara Térmica IoT
 * ============================================================================
 * UART0 (hardware):
 *   PD0 (D0)  : RXD  <- ESP32 TX2 (GPIO17)
 *   PD1 (D1)  : TXD  -> Divisor 1k/2,2k -> ESP32 RX2 (GPIO16)
 *
 * Encoder Rotativo + Botão:
 *   PD2 (D2)  : Encoder CLK (INT0, INPUT_PULLUP)
 *   PD3 (D3)  : Encoder DT  (INT1, INPUT_PULLUP)
 *   PD4 (D4)  : Encoder SW  (INPUT_PULLUP)
 *
 * LCD 16x2 HD44780 via mochila I2C PCF8574 (TWI bare metal 100 kHz, 0x27/0x3F):
 *   PC4 (A4)  : SDA
 *   PC5 (A5)  : SCL
 *
 * Atuadores (PWM por hardware/timer, zero conflito; potência direta da fonte):
 *   Timer0    : Tick 1 ms (Time-Triggered Scheduler + confirmação de largura do tacômetro)
 *   Timer1    : Phase-Correct PWM 25 kHz (modo 11, TOP = OCR1A = 320, prescaler 1),
 *               padrão de cooler de 4 fios
 *     PB2 (D10) / OC1B : fio azul (PWM) do cooler 12 V 4 fios, via 200R em série
 *     PB1 (D9)         : tacômetro (coletor aberto, 2 pulsos/volta), via 1k em série,
 *                        com pull-up interno; PCINT1 cancela qualquer retorno a HIGH e o
 *                        Timer0 confirma apenas pulsos LOW contínuos (>= 1..2 ms)
 *   Timer2    : CTC 4 us/tick -> PWM 50 Hz (20 ms) para o servo da tampa (passos manuais)
 *     PB3 (D11)        : fio laranja (PWM) do servo TowerPro MG996R, via 330R em série
 *                        (alimentação direta de 6,0 V / 2,5 A da fonte)
 *
 * Carga térmica: lâmpada halógena sempre ligada em fontes isoladas (Keithley 2 + 3 em série).
 *
 * Sensores:
 *   PC0 (A0)  : LM35 (ADC0, Vref interno 1.1 V -> 0..110 C, ~0.107 C/step)
 *   PC1 (A1)  : Fim de curso KW4-3Z-3 (INPUT_PULLUP, ativo em LOW = porta aberta)
 *
 * Livres (8/20): D5, D6, D7, D8, D12, D13, A2, A3
 * ============================================================================ */

/* Comunicação UART */
#define UART_BAUD           38400UL

/* Controle PID — períodos (ms) */
#define PID_PERIOD_MS       100U     /* 10 Hz */
#define PID_DT_SEC          0.1f
#define TELEMETRY_PERIOD_MS 500U     /* 2 Hz */
#define LCD_PERIOD_MS       200U     /* 5 Hz */
#define INPUT_PERIOD_MS     10U      /* 100 Hz (botão + fim de curso) */

/* Limites seguros de operação */
#define SP_MIN_C            18.0f
#define SP_MAX_C            65.0f
#define KP_MIN              0.0f
#define KP_MAX              200.0f
#define KI_MIN              0.0f
#define KI_MAX              50.0f
#define KD_MIN              0.0f
#define KD_MAX              100.0f

/* Valores padrão iniciais do controlador */
#define DEFAULT_SP_C        30.0f
#define DEFAULT_KP          12.0f
#define DEFAULT_KI          0.80f
#define DEFAULT_KD          4.00f

/* Modo inicial: 1 = começa com planta térmica simulada (testes de bancada);
 * 0 = sensor LM35 real no ADC0. Pode ser alternado em tempo real via UART ou menu. */
#ifndef DEFAULT_SIM_MODE
#define DEFAULT_SIM_MODE    0U
#endif

/* Calibração do ADC com Vref interno de 1.1 V (ajustável por unidade de chip) */
#define ADC_VREF_MV         1100.0f

/* Canal ADC do LM35 */
#define LM35_ADC_CH         0U   /* A0 */

/* Planta simulada (SIM=1): aquecimento da lâmpada sempre ligada, em degC/s */
#define SIM_LAMP_HEAT_RATE  0.84f

/* Cooler: duty mínimo efetivo para vencer inércia (0% desliga) */
#define COOLER_MIN_RUN_PCT  20U
#define COOLER_PWM_TOP      320U   /* 16 MHz / (2 x 320) = 25 kHz */

/* Servo da tampa (TowerPro MG996R 360 deg rotação contínua em PB3/D11, Timer2 50 Hz).
 * Controle acoplado ao PID com curso calibrado na maquete + ajuste manual:
 * - Abre automaticamente SERVO_OPEN_STEPS (+3 passos) com cooler >= 70% ou falha térmica.
 * - Fecha 1 passo por vez com cooler <= 55% (histerese), parando assim que o fim de curso
 *   indica tampa fechada (door=0) ou no limite seguro SERVO_CLOSE_MAX_STEPS (5 passos).
 * - Setas do dashboard e tela SERVO do encoder continuam operando normalmente. */
#define SERVO_PERIOD_MS             20U    /* tarefa do servo: 1 quadro de 50 Hz */
#define SERVO_STOP_US               1500U  /* ponto morto (parado) do MG996R 360 deg */
#define SERVO_POS_US                1360U  /* sentido positivo: abre tampa (seta direita / horário) */
#define SERVO_NEG_US                1640U  /* sentido negativo: fecha tampa (seta esquerda / anti-horário) */
#define SERVO_STEP_DEG              10U    /* ângulo nominal de um passo */
#define SERVO_STEP_MS               60U    /* giro por passo (3 quadros) */
#define SERVO_STEP_GAP_MS           40U    /* pausa parado entre passos seguidos */
#define SERVO_JOG_MAX_PENDING       36     /* passos acumulados no máximo (1 volta) */
#define SERVO_AUTO_OPEN_COOLER_PCT  70.0f  /* abre tampa quando cooler >= 70% */
#define SERVO_AUTO_CLOSE_COOLER_PCT 55.0f  /* histerese: fecha quando cooler <= 55% */
#define SERVO_OPEN_STEPS            3      /* curso útil calibrado na caixa (libera fim de curso) */
#define SERVO_CLOSE_MAX_STEPS       5      /* trava máxima fechando se fim de curso falhar */

/* Monitor do tacômetro (avaliado a cada 1 s) */
#define FAN_PERIOD_MS          1000U
#define FAN_STALL_MIN_CMD_PCT  30U    /* só cobra rotação com comando >= 30% */
#define FAN_STALL_RPM          300U   /* abaixo disso, considerado parado */
#define FAN_STALL_SECONDS      3U     /* tempo de partida tolerado */

/* Segurança térmica (avaliada a cada ciclo de controle de 100 ms).
 * LM35 no circuito básico só mede de +2 C a +110 C (saturação com Vref 1,1 V):
 * leituras fora de [SENSOR_MIN, SENSOR_MAX] indicam sensor aberto, em curto ou saturado. */
#define SAFETY_SENSOR_MIN_C      5.0f
#define SAFETY_SENSOR_MAX_C      105.0f
#define SAFETY_OVERTEMP_C        75.0f   /* força ventilação máxima (limite da caixa de MDF) */
#define SAFETY_OVERTEMP_CLEAR_C  70.0f   /* histerese de retorno */
#define SAFETY_FAULT_SAMPLES     3U      /* 300 ms de leituras ruins para disparar */
#define SAFETY_RECOVER_SAMPLES   10U     /* 1 s de leituras válidas para liberar falha de sensor */

/* Filtro passa-baixa da derivada do erro (0 < alpha <= 1) */
#define PID_D_FILTER_ALPHA  0.30f

#endif /* CONFIG_H */
