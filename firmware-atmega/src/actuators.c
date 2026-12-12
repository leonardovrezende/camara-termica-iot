#include "actuators.h"
#include "config.h"
#include <avr/io.h>

static uint8_t g_cooler_pct = 0;

void actuators_init(void) {
    /* PB3 (D11 / OC2A) = Cooler 12V via TIP122 */
    DDRB |= (1U << PB3);

    /* Timer2: Phase-Correct PWM (0..255), prescaler 128 -> ~245 Hz
     * Seguro para TIP122 + 1N4007, e OCR2A=0 garante 0V sem glitch. */
    OCR2A  = 0U;
    TCCR2A = (1U << COM2A1) | (1U << WGM20);
    TCCR2B = (1U << CS22)   | (1U << CS20);

    actuators_set_cooler_pct(0.0f);
}

void actuators_set_cooler_pct(float pct) {
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;

    uint8_t cmd_pct = (uint8_t)(pct + 0.5f);
    g_cooler_pct = cmd_pct;

    if (cmd_pct == 0U) {
        OCR2A = 0U;
        return;
    }

    /* Mapeia 1..100% para [COOLER_MIN_RUN_PCT..100%] no PWM real,
     * garantindo torque mínimo para o cooler DC 12V girar sem travar. */
    uint16_t eff_pct = COOLER_MIN_RUN_PCT +
                       ((uint16_t)cmd_pct * (100U - COOLER_MIN_RUN_PCT)) / 100U;
    if (eff_pct > 100U) eff_pct = 100U;
    OCR2A = (uint8_t)((eff_pct * 255U) / 100U);
}

uint8_t actuators_get_cooler_pct(void) { return g_cooler_pct; }
