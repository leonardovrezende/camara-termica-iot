#include "encoder.h"
#include "config.h"
#include <avr/io.h>
#include <avr/interrupt.h>

/* Encoder rotativo:
 *   PD2 (D2 / INT0) = CLK (A)
 *   PD3 (D3 / INT1) = DT  (B)
 *   PD4 (D4)        = SW  (Botão, ativo em LOW)
 * Fim de curso KW4-3Z-3:
 *   PC1 (A1)        = Porta (INPUT_PULLUP; COM->GND, NC->A1 => LOW = porta aberta) */

/* Tabela de transição Gray code (imune a bounce) */
static const int8_t g_qem_table[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

static volatile uint8_t g_enc_state  = 0;
static volatile int8_t  g_enc_sub    = 0;
static volatile int8_t  g_enc_steps  = 0;

static uint8_t g_btn_hold_ticks = 0;
static bool    g_btn_long_fired = false;
static bool    g_btn_short_evt  = false;
static bool    g_btn_long_evt   = false;

static uint8_t g_door_debounce  = 0;
static bool    g_door_open      = false;

static inline uint8_t read_ab(void) {
    uint8_t p = PIND;
    uint8_t a = (p & (1U << PD2)) ? 1U : 0U;
    uint8_t b = (p & (1U << PD3)) ? 1U : 0U;
    return (uint8_t)((a << 1) | b);
}

static inline void encoder_isr_common(void) {
    uint8_t ab  = read_ab();
    uint8_t idx = (uint8_t)((g_enc_state << 2) | ab);
    g_enc_state = ab;
    int8_t delta = g_qem_table[idx];
    if (delta != 0) {
        g_enc_sub += delta;
        if (g_enc_sub >= 4) {
            g_enc_sub = 0;
            if (g_enc_steps < 120) g_enc_steps++;
        } else if (g_enc_sub <= -4) {
            g_enc_sub = 0;
            if (g_enc_steps > -120) g_enc_steps--;
        }
    }
}

void inputs_init(void) {
    /* Encoder CLK, DT, SW como entrada com pull-up interno */
    DDRD  &= (uint8_t)~((1U << PD2) | (1U << PD3) | (1U << PD4));
    PORTD |= (1U << PD2) | (1U << PD3) | (1U << PD4);

    /* Fim de curso em PC1 (A1) como entrada com pull-up interno */
    DDRC  &= (uint8_t)~(1U << PC1);
    PORTC |= (1U << PC1);

    g_enc_state = read_ab();
    g_enc_sub   = 0;
    g_enc_steps = 0;

    /* Interrupção em qualquer mudança lógica de INT0 (PD2) e INT1 (PD3) */
    EICRA = (1U << ISC00) | (1U << ISC10);
    EIMSK = (1U << INT0)  | (1U << INT1);
}

void inputs_poll_10ms(void) {
    /* Botão do encoder (ativo LOW) */
    bool pressed = ((PIND & (1U << PD4)) == 0U);
    if (pressed) {
        if (g_btn_hold_ticks < 250U) {
            g_btn_hold_ticks++;
        }
        if (g_btn_hold_ticks == 80U && !g_btn_long_fired) { /* 800 ms */
            g_btn_long_fired = true;
            g_btn_long_evt   = true;
        }
    } else {
        if (g_btn_hold_ticks >= 3U && !g_btn_long_fired) { /* >= 30 ms debounce */
            g_btn_short_evt = true;
        }
        g_btn_hold_ticks = 0;
        g_btn_long_fired = false;
    }

    /* Fim de curso da porta (ativo LOW = aberta, debounce 30 ms) */
    bool raw_open = ((PINC & (1U << PC1)) == 0U);
    if (raw_open != g_door_open) {
        g_door_debounce++;
        if (g_door_debounce >= 3U) {
            g_door_open     = raw_open;
            g_door_debounce = 0;
        }
    } else {
        g_door_debounce = 0;
    }
}

int8_t encoder_take_steps(void) {
    uint8_t sreg = SREG;
    cli();
    int8_t s = g_enc_steps;
    g_enc_steps = 0;
    SREG = sreg;
    return s;
}

bool encoder_take_press(void) {
    bool evt = g_btn_short_evt;
    g_btn_short_evt = false;
    return evt;
}

bool encoder_take_long_press(void) {
    bool evt = g_btn_long_evt;
    g_btn_long_evt = false;
    return evt;
}

bool door_is_open(void) {
    return g_door_open;
}

ISR(INT0_vect) {
    encoder_isr_common();
}

ISR(INT1_vect) {
    encoder_isr_common();
}
