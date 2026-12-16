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

/* Filtro de pulsos do tacômetro (D9): exige sinal LOW contínuo por pelo menos
 * TACH_MIN_LOW_TICKS ticks de 1 ms (1 a 2 ms sem retorno a HIGH), rejeitando
 * acoplamento do PWM de 25 kHz (< 40 us) sem perder pulsos reais do Delta 80 mm. */
#define TACH_MIN_LOW_TICKS  2U

typedef struct {
    uint8_t low_ticks;
    bool    counted;
} tach_filter_t;

uint16_t fan_rpm_from_pulses(uint16_t pulses, uint16_t window_ms);
void     fan_monitor_init(fan_monitor_t *f);
/* Chamada uma vez por segundo; devolve WARN_FAN_STALL ou 0. */
uint8_t  fan_monitor_update(fan_monitor_t *f, uint8_t cooler_pct, uint16_t rpm);

void     tach_filter_init(tach_filter_t *t);
/* Chamada na borda do pino (PCINT1): retorna true se contar um pulso na borda. */
bool     tach_filter_edge(tach_filter_t *t, bool pin_low);
/* Chamada a cada 1 ms (Timer0): retorna true quando um pulso LOW estável é confirmado. */
bool     tach_filter_tick_1ms(tach_filter_t *t, bool pin_low);

#endif /* FAN_MONITOR_H */
