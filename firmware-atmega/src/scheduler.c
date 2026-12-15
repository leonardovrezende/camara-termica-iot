#include "scheduler.h"
#include "actuators.h"
#include "config.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdbool.h>

typedef struct {
    sched_task_fn fn;
    uint16_t      period_ms;
    uint16_t      delay_ms;
} sched_entry_t;

static sched_entry_t g_tasks[SCHED_MAX_TASKS];
static volatile uint16_t g_pending_ticks = 0;
static volatile uint32_t g_millis        = 0;

void scheduler_init(void) {
    for (uint8_t i = 0; i < SCHED_MAX_TASKS; i++) {
        g_tasks[i].fn        = 0;
        g_tasks[i].period_ms = 0;
        g_tasks[i].delay_ms  = 0;
    }
    g_pending_ticks = 0;
    g_millis        = 0;

    /* Timer0 CTC: 16 MHz / 64 / (249 + 1) = 1000 Hz (1 ms exato) */
    TCCR0A = (1U << WGM01);
    TCCR0B = (1U << CS01) | (1U << CS00);
    OCR0A  = 249U;
    TCNT0  = 0U;
    TIMSK0 = (1U << OCIE0A);
}

int8_t scheduler_add(sched_task_fn fn, uint16_t period_ms, uint16_t delay_ms) {
    for (uint8_t i = 0; i < SCHED_MAX_TASKS; i++) {
        if (g_tasks[i].fn == 0) {
            g_tasks[i].fn        = fn;
            g_tasks[i].period_ms = period_ms;
            g_tasks[i].delay_ms  = delay_ms;
            return (int8_t)i;
        }
    }
    return -1;
}

void scheduler_tick(void) {
    g_millis++;
    if (g_pending_ticks < 65535U) {
        g_pending_ticks++;
    }
}

void scheduler_dispatch(void) {
    while (true) {
        uint8_t sreg = SREG;
        cli();
        bool has_tick = (g_pending_ticks > 0U);
        if (has_tick) {
            g_pending_ticks--;
        }
        SREG = sreg;

        if (!has_tick) {
            break;
        }

        for (uint8_t i = 0; i < SCHED_MAX_TASKS; i++) {
            if (g_tasks[i].fn == 0) continue;
            if (g_tasks[i].delay_ms == 0U) {
                g_tasks[i].fn();
                if (g_tasks[i].period_ms == 0U) {
                    g_tasks[i].fn = 0;
                } else {
                    g_tasks[i].delay_ms = g_tasks[i].period_ms - 1U;
                }
            } else {
                g_tasks[i].delay_ms--;
            }
        }
    }
}

uint32_t scheduler_millis(void) {
    uint8_t sreg = SREG;
    cli();
    uint32_t ms = g_millis;
    SREG = sreg;
    return ms;
}

ISR(TIMER0_COMPA_vect) {
    scheduler_tick();
    actuators_poll_tach_1ms();
}
