#include "actuators.h"
#include "config.h"
#include <avr/interrupt.h>
#include <avr/io.h>

/* Timer2 em CTC com prescaler 64 @ 16 MHz -> 4 us por tick.
 * Período de servo padrão: 20 ms = 5000 ticks. */
#define SERVO_TICK_US       4U
#define SERVO_FRAME_TICKS   5000U
#define SERVO_MAX_CHUNK     250U

static uint8_t  g_cooler_pct = 0U;
static uint8_t  g_servo_pct  = 0U;
static volatile uint16_t g_tach_pulses       = 0U;
static uint8_t  g_tach_state                 = 1U;
static uint8_t  g_tach_prev                  = 1U;
static volatile uint16_t g_servo_pulse_ticks = (SERVO_CLOSED_US / SERVO_TICK_US);

/* Estado interno da máquina de pulsos do Timer2 (acessado só na ISR) */
static uint8_t  g_servo_high = 0U;
static uint16_t g_servo_rem  = 0U;
static uint16_t g_servo_latched_pulse = (SERVO_CLOSED_US / SERVO_TICK_US);

/* Divide 'rem' em passos <= 250 ticks mantendo cada passo >= 125 ticks (500 us),
 * impedindo intervalos curtos demais para o atendimento da ISR. */
static uint8_t servo_next_step(uint16_t rem) {
    if (rem > (SERVO_MAX_CHUNK + 10U)) {
        return SERVO_MAX_CHUNK;
    }
    if (rem > SERVO_MAX_CHUNK) {
        return (uint8_t)(rem / 2U);
    }
    return (uint8_t)rem;
}

void actuators_init(void) {
    /* PB2 (D10 / OC1B) = PWM do cooler (fio azul) */
    DDRB |= (1U << PB2);

    /* Timer1, modo 11: Phase-Correct PWM com TOP = OCR1A, prescaler 1.
     * 16 MHz / (2 * 320) = 25 kHz, a frequência do padrão de coolers de 4 fios
     * (fora da faixa audível). Saída em OC1B, não invertida; OCR1B = 0 mantém 0 V. */
    OCR1B  = 0U;
    OCR1A  = COOLER_PWM_TOP;
    TCCR1A = (1U << COM1B1) | (1U << WGM11) | (1U << WGM10);
    TCCR1B = (1U << WGM13)  | (1U << CS10);

    /* PB1 (D9) = tacômetro (coletor aberto) via 1k em série, com pull-up interno.
     * Amostrado a 1 kHz em actuators_poll_tach_1ms() com filtro de 2 ms para
     * rejeitar acoplamento do PWM de 25 kHz no cabo trançado. */
    DDRB  &= (uint8_t)~(1U << PB1);
    PORTB |= (1U << PB1);
    g_tach_state = 1U;
    g_tach_prev  = 1U;

    /* PB3 (D11) = PWM 50 Hz do servo MG996R gerado pelo Timer2 em CTC (4 us/tick). */
    DDRB  |= (1U << PB3);
    PORTB &= (uint8_t)~(1U << PB3);
    actuators_set_servo_pct(0.0f);

    g_servo_high = 0U;
    g_servo_rem  = 0U;
    TCCR2A = (1U << WGM21);       /* CTC, TOP = OCR2A */
    TCNT2  = 0U;
    OCR2A  = SERVO_MAX_CHUNK - 1U; /* primeiro pulso dispara em 1 ms */
    TIMSK2 = (1U << OCIE2A);
    TCCR2B = (1U << CS22);        /* prescaler 64 -> 250 kHz (4 us/tick) */

    actuators_set_cooler_pct(0.0f);
}

void actuators_set_cooler_pct(float pct) {
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;

    uint8_t cmd_pct = (uint8_t)(pct + 0.5f);
    g_cooler_pct = cmd_pct;

    if (cmd_pct == 0U) {
        OCR1B = 0U;
        return;
    }

    /* Mapeia 1..100% para [COOLER_MIN_RUN_PCT..100%] no PWM real,
     * garantindo que o cooler parta mesmo com comandos pequenos. */
    uint16_t eff_pct = COOLER_MIN_RUN_PCT +
                       ((uint16_t)cmd_pct * (100U - COOLER_MIN_RUN_PCT)) / 100U;
    if (eff_pct > 100U) eff_pct = 100U;
    OCR1B = (uint16_t)((eff_pct * COOLER_PWM_TOP) / 100U);
}

uint8_t actuators_get_cooler_pct(void) { return g_cooler_pct; }

void actuators_set_servo_pct(float pct) {
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;

    uint8_t cmd_pct = (uint8_t)(pct + 0.5f);
    g_servo_pct = cmd_pct;

    uint16_t pulse_us = (uint16_t)(SERVO_CLOSED_US +
                        ((uint32_t)cmd_pct * (SERVO_OPEN_US - SERVO_CLOSED_US)) / 100UL);
    uint16_t ticks = pulse_us / SERVO_TICK_US;

    uint8_t sreg = SREG;
    cli();
    g_servo_pulse_ticks = ticks;
    SREG = sreg;
}

uint8_t actuators_get_servo_pct(void) { return g_servo_pct; }

void actuators_poll_tach_1ms(void) {
    uint8_t cur = (PINB & (1U << PB1)) ? 1U : 0U;
    if (cur == g_tach_prev && cur != g_tach_state) {
        g_tach_state = cur;
        if (cur == 0U) {
            g_tach_pulses++;
        }
    }
    g_tach_prev = cur;
}

uint16_t actuators_take_tach_pulses(void) {
    uint8_t sreg = SREG;
    cli();
    uint16_t n = g_tach_pulses;
    g_tach_pulses = 0U;
    SREG = sreg;
    return n;
}

ISR(TIMER2_COMPA_vect) {
    if (g_servo_rem == 0U) {
        if (!g_servo_high) {
            /* Início do pulso HIGH de 1000..1600 us em PB3 (D11) */
            g_servo_latched_pulse = g_servo_pulse_ticks;
            PORTB |= (1U << PB3);
            g_servo_high = 1U;
            g_servo_rem  = g_servo_latched_pulse;
        } else {
            /* Fim do pulso HIGH -> mantém LOW até completar 20,000 ms exatos */
            PORTB &= (uint8_t)~(1U << PB3);
            g_servo_high = 0U;
            g_servo_rem  = SERVO_FRAME_TICKS - g_servo_latched_pulse;
        }
    }

    uint8_t step = servo_next_step(g_servo_rem);
    g_servo_rem -= step;
    OCR2A = (uint8_t)(step - 1U);
}
