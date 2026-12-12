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
 * Atuadores (PWM por hardware, zero conflito de timers):
 *   Timer0    : Tick 1 ms (Time-Triggered Scheduler)
 *   Timer1    : Fast PWM 50 Hz (TOP = ICR1 = 39999, prescaler 8)
 *     PB1 (D9)  / OC1A : Servo SG90 (damper / aleta)
 *     PB2 (D10) / OC1B : Resistor 22R 25W via SparkFun PRT-11214 (MOSFET)
 *   Timer2    : Phase-Correct PWM ~245 Hz (prescaler 128, seguro p/ TIP122 + 1N4007)
 *     PB3 (D11) / OC2A : Cooler 12V via TIP122 (base com 1k) + 1N4007
 *
 * Sensores:
 *   PC0 (A0)  : LM35 (ADC0, Vref interno 1.1 V -> 0..110 C, ~0.107 C/step)
 *   PC1 (A1)  : Fim de curso KW4-3Z-3 (INPUT_PULLUP, ativo em LOW = porta aberta)
 *
 * Livres: PC2 (A2), PC3 (A3), PC4 (A4/SDA), PC5 (A5/SCL)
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
#define DEFAULT_HEATER_PCT  60U

/* Modo inicial: 1 = começa com planta térmica simulada (testes de bancada);
 * 0 = sensor LM35 real no ADC0. Pode ser alternado em tempo real via UART ou menu. */
#ifndef DEFAULT_SIM_MODE
#define DEFAULT_SIM_MODE    0U
#endif

/* Calibração do ADC com Vref interno de 1.1 V (ajustável por unidade de chip) */
#define ADC_VREF_MV         1100.0f

/* Calibração do Servo SG90 (ticks de 0.5 us no Timer1) */
#define SERVO_MIN_TICKS     1200U    /* 0.6 ms -> 0 deg (aleta fechada) */
#define SERVO_MAX_TICKS     4600U    /* 2.3 ms -> 180 deg (aleta aberta) */
#define SERVO_CLOSED_DEG    15U
#define SERVO_OPEN_DEG      165U

/* Cooler: duty mínimo efetivo para vencer inércia (0% desliga) */
#define COOLER_MIN_RUN_PCT  20U

/* Segurança térmica (avaliada a cada ciclo de controle de 100 ms).
 * LM35 no circuito básico só mede de +2 C a +110 C (saturação com Vref 1,1 V):
 * leituras fora de [SENSOR_MIN, SENSOR_MAX] indicam sensor aberto, em curto ou saturado. */
#define SAFETY_SENSOR_MIN_C      5.0f
#define SAFETY_SENSOR_MAX_C      105.0f
#define SAFETY_OVERTEMP_C        75.0f   /* desliga a lâmpada e força ventilação máxima */
#define SAFETY_OVERTEMP_CLEAR_C  70.0f   /* histerese de retorno */
#define SAFETY_FAULT_SAMPLES     3U      /* 300 ms de leituras ruins para disparar */
#define SAFETY_RECOVER_SAMPLES   10U     /* 1 s de leituras válidas para liberar falha de sensor */

/* Filtro passa-baixa da derivada do erro (0 < alpha <= 1) */
#define PID_D_FILTER_ALPHA  0.30f

#endif /* CONFIG_H */
