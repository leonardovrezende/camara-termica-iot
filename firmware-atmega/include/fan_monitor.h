#ifndef FAN_MONITOR_H
#define FAN_MONITOR_H

#include <stdbool.h>
#include <stdint.h>

/* Cooler Delta QUR0812SH (4 fios, PWM): o tacômetro (fio amarelo) dá 2 pulsos por volta.
 * Se o cooler for comandado acima de FAN_STALL_MIN_CMD_PCT e ficar abaixo de
 * FAN_STALL_RPM por FAN_STALL_SECONDS, sobe o aviso de cooler parado (travado,
 * desconectado ou sem os 12 V). É aviso, não falha: a sobretemperatura continua
 * sendo a proteção final, já que a lâmpada não é desligável. */
#define WARN_FAN_STALL  0x08U  /* bit no campo warn da telemetria (bits 0..2 = sensor_fusion.h) */

typedef struct {
    uint8_t stall_count;  /* segundos seguidos comandado e parado */
    bool    stalled;
} fan_monitor_t;

uint16_t fan_rpm_from_pulses(uint16_t pulses, uint16_t window_ms);
void     fan_monitor_init(fan_monitor_t *f);
/* Chamada uma vez por segundo; devolve WARN_FAN_STALL ou 0. */
uint8_t  fan_monitor_update(fan_monitor_t *f, uint8_t cooler_pct, uint16_t rpm);

#endif /* FAN_MONITOR_H */
