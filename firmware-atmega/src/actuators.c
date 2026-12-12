#include "actuators.h"
#include "config.h"
#include <avr/interrupt.h>
#include <avr/io.h>

static uint8_t g_cooler_pct = 0;
static volatile uint16_t g_tach_pulses = 0;

void actuators_init(void) {
    /* PB2 (D10 / OC1B) = PWM do cooler (fio azul) */
    DDRB |= (1U << PB2);

    /* Timer1, modo 11: Phase-Correct PWM com TOP = OCR1A, prescaler 1.
     * 16 MHz / (2 * 320) = 25 kHz, a frequência do padrão de coolers de 4 fios
     * (fora da faixa audível). Saída em OC1B, não invertida; OCR1B = 0 mantém 0 V.
     * TOP em OCR1A (e não em ICR1) deixa o pino ICP1/PB0, que é o D7 do LCD, sem
     * qualquer relação com o PWM. */
    OCR1B  = 0U;
    OCR1A  = COOLER_PWM_TOP;
    TCCR1A = (1U << COM1B1) | (1U << WGM11) | (1U << WGM10);
    TCCR1B = (1U << WGM13)  | (1U << CS10);

    /* PB1 (D9) = tacômetro (fio amarelo, coletor aberto) via 1k em série, com o
     * pull-up interno (~35k): nível baixo ~0,14 V, sobra margem a ~160 Hz.
     * Interrupção por mudança de nível (PCINT1); conta só as bordas de descida. */
    DDRB  &= (uint8_t)~(1U << PB1);
    PORTB |= (1U << PB1);
    PCMSK0 |= (1U << PCINT1);
    PCICR  |= (1U << PCIE0);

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

uint16_t actuators_take_tach_pulses(void) {
    uint8_t sreg = SREG;
    cli();
    uint16_t n = g_tach_pulses;
    g_tach_pulses = 0U;
    SREG = sreg;
    return n;
}

ISR(PCINT0_vect) {
    if ((PINB & (1U << PB1)) == 0U) {
        g_tach_pulses++;
    }
}
