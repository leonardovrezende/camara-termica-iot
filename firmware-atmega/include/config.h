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
 *   PD1 (D1)  : TXD  -> Divisor 1k/2k -> ESP32 RX2 (GPIO16)
 *
 * Encoder Rotativo + Botão:
 *   PD2 (D2)  : Encoder CLK (INT0, INPUT_PULLUP)
 *   PD3 (D3)  : Encoder DT  (INT1, INPUT_PULLUP)
 *   PD4 (D4)  : Encoder SW  (INPUT_PULLUP)
 *
 * LCD 16x2 HD44780 (modo 4 bits paralelo):
 *   PD5 (D5)  : LCD D4
 *   PD6 (D6)  : LCD D5
 *   PD7 (D7)  : LCD D6
 *   PB0 (D8)  : LCD D7
 *   PB4 (D12) : LCD RS
 *   PB5 (D13) : LCD E
 *
 * Atuador (PWM por hardware, zero conflito de timers):
 *   Timer0    : Tick 1 ms (Time-Triggered Scheduler)
 *   Timer1    : Phase-Correct PWM 25 kHz (modo 11, TOP = OCR1A = 320, prescaler 1),
 *               padrão de cooler de 4 fios
 *     PB2 (D10) / OC1B   : fio azul (PWM) do cooler Delta QUR0812SH, via 200R em série
 *                          (pull-up interno do cooler: ~2,9k para 5,6 V medidos)
 *     PB1 (D9)  / PCINT1 : fio amarelo (tacômetro, coletor aberto, 2 pulsos/volta), via 1k em
 *                          série, com o pull-up interno do ATmega
 *   Timer2    : livre
 *   O fio vermelho do cooler fica direto nos +12 V (CH2) e o preto no GND comum.
 *
 * Carga térmica: lâmpada halógena sempre ligada em outro canal da fonte DC
 * (não é controlada pelo ATmega).
 *
 * Sensores:
 *   PC0 (A0)  : LM35 1 (ADC0, Vref interno 1.1 V -> 0..110 C, ~0.107 C/step)
 *   PC2 (A2)  : LM35 2 (ADC2), lado a lado com o LM35 1 (redundância, ver sensor_fusion.h)
 *   PC1 (A1)  : Fim de curso KW4-3Z-3 (INPUT_PULLUP, ativo em LOW = porta aberta)
 *
 * Livres: PB3 (D11), PC3 (A3), PC4 (A4/SDA), PC5 (A5/SCL)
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

/* Canais ADC dos dois LM35 */
#define LM35_1_ADC_CH       0U   /* A0 */
#define LM35_2_ADC_CH       2U   /* A2 */

/* Redundância dos LM35 (lado a lado). Precisão típica do LM35: ±0,5 a ±1 C cada,
 * então até 2 C de diferença é normal; acima disso por 1 s, aviso de divergência. */
#define FUSION_DIVERGE_C        2.0f
#define FUSION_DIVERGE_CLEAR_C  1.5f   /* histerese de retorno */
#define FUSION_DIVERGE_SAMPLES  10U    /* 10 x 100 ms = 1 s */

/* Planta simulada (SIM=1): aquecimento da lâmpada sempre ligada, em degC/s */
#define SIM_LAMP_HEAT_RATE  0.84f

/* Cooler: duty mínimo efetivo para vencer inércia (0% desliga) */
#define COOLER_MIN_RUN_PCT  20U
#define COOLER_PWM_TOP      320U   /* 16 MHz / (2 x 320) = 25 kHz */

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
