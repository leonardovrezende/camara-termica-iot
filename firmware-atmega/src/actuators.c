#include "actuators.h"
#include "config.h"
#include <avr/io.h>

static uint8_t g_cooler_pct = 0;
static uint8_t g_servo_deg  = SERVO_CLOSED_DEG;
static uint8_t g_heater_pct = 0;

void actuators_init(void) {
    /* PB1 (D9 / OC1A) = Servo SG90
     * PB2 (D10 / OC1B) = Aquecedor 22R/25W via SparkFun PRT-11214
     * PB3 (D11 / OC2A) = Cooler 12V via TIP122 */
    DDRB |= (1U << PB1) | (1U << PB2) | (1U << PB3);

    /* Timer1: Fast PWM TOP=ICR1, prescaler 8 -> 0.5 us/tick, ICR1=39999 -> 50.00 Hz */
    ICR1   = 39999U;
    OCR1A  = SERVO_MIN_TICKS;
    OCR1B  = 0U;
    TCCR1A = (1U << COM1A1) | (1U << COM1B1) | (1U << WGM11);
    TCCR1B = (1U << WGM13)  | (1U << WGM12)  | (1U << CS11);

    /* Timer2: Phase-Correct PWM (0..255), prescaler 128 -> ~245 Hz
     * Seguro para TIP122 + 1N4007, e OCR2A=0 garante 0V sem glitch. */
    OCR2A  = 0U;
    TCCR2A = (1U << COM2A1) | (1U << WGM20);
    TCCR2B = (1U << CS22)   | (1U << CS20);

    actuators_set_cooler_pct(0.0f);
    actuators_set_servo_deg(SERVO_CLOSED_DEG);
    actuators_set_heater_pct(0U);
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

void actuators_set_servo_deg(uint8_t deg) {
    if (deg > 180U) deg = 180U;
    g_servo_deg = deg;
    uint32_t span  = (uint32_t)(SERVO_MAX_TICKS - SERVO_MIN_TICKS);
    uint16_t ticks = (uint16_t)(SERVO_MIN_TICKS + (span * deg) / 180UL);
    OCR1A = ticks;
}

void actuators_set_heater_pct(uint8_t pct) {
    if (pct > 100U) pct = 100U;
    g_heater_pct = pct;
    OCR1B = (uint16_t)(((uint32_t)pct * 39999UL) / 100UL);
}

uint8_t actuators_get_cooler_pct(void) { return g_cooler_pct; }
uint8_t actuators_get_servo_deg(void)  { return g_servo_deg;  }
uint8_t actuators_get_heater_pct(void) { return g_heater_pct; }
