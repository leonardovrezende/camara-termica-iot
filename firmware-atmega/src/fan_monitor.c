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
