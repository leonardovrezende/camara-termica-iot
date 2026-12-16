#include "fan_monitor.h"
#include "config.h"

uint16_t fan_rpm_from_pulses(uint16_t pulses, uint16_t window_ms) {
    if (window_ms == 0U) return 0U;
    /* rpm = (pulsos / 2 por volta) / (janela em minutos) */
    uint32_t rpm = ((uint32_t)pulses * 60000UL) / (2UL * window_ms);
    return (rpm > 65535UL) ? 65535U : (uint16_t)rpm;
}

void fan_monitor_init(fan_monitor_t *f) {
    f->stall_count = 0U;
    f->stalled     = false;
}

uint8_t fan_monitor_update(fan_monitor_t *f, uint8_t cooler_pct, uint16_t rpm) {
    if (rpm >= FAN_STALL_RPM) {
        /* Girando: qualquer suspeita anterior cai na hora */
        f->stall_count = 0U;
        f->stalled     = false;
    } else if (cooler_pct >= FAN_STALL_MIN_CMD_PCT) {
        if (f->stall_count < 255U) f->stall_count++;
        if (f->stall_count >= FAN_STALL_SECONDS) f->stalled = true;
    } else {
        /* Comando baixo: parado é esperado. Mantém o aviso até ver o cooler girar. */
        f->stall_count = 0U;
    }
    return f->stalled ? WARN_FAN_STALL : 0U;
}

void tach_filter_init(tach_filter_t *t) {
    t->low_ticks = 0U;
    t->counted   = false;
}

bool tach_filter_edge(tach_filter_t *t, bool pin_low) {
    if (!pin_low) {
        /* Qualquer retorno a HIGH (inclusive fim de glitch de 25 kHz) cancela a
         * contagem em andamento, impedindo pulsos curtos de virar RPM falso. */
        t->low_ticks = 0U;
        t->counted   = false;
    }
    return false;
}

bool tach_filter_tick_1ms(tach_filter_t *t, bool pin_low) {
    if (!pin_low) {
        t->low_ticks = 0U;
        t->counted   = false;
        return false;
    }
    if (t->low_ticks < 255U) {
        t->low_ticks++;
    }
    if (t->low_ticks >= TACH_MIN_LOW_TICKS && !t->counted) {
        t->counted = true;
        return true;
    }
    return false;
}
