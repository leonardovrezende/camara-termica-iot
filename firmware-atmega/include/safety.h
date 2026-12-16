#ifndef SAFETY_H
#define SAFETY_H

#include <stdbool.h>
#include <stdint.h>

/* Códigos de falha (também enviados como 14º campo da telemetria) */
typedef enum {
    SAFETY_OK           = 0,
    SAFETY_SENSOR_FAULT = 1, /* LM35 fora da faixa física: aberto, em curto ou saturado */
    SAFETY_OVERTEMP     = 2  /* Câmara acima de SAFETY_OVERTEMP_C */
} safety_fault_t;

typedef struct {
    safety_fault_t fault;
    uint8_t        bad_count;  /* leituras inválidas consecutivas */
    uint8_t        good_count; /* leituras válidas consecutivas durante falha de sensor */
    uint8_t        hot_count;  /* leituras consecutivas acima de SAFETY_OVERTEMP_C */
} safety_state_t;

void           safety_init(safety_state_t *s);
safety_fault_t safety_update(safety_state_t *s, float temp_c);

/* Comando final do cooler (0..100%) a partir da falha ativa e da saída do PID.
 * Como a lâmpada não é controlável, qualquer falha força ventilação máxima. */
float safety_cooler_cmd(safety_fault_t fault, float pid_out_pct);

/* Comando final do servo da tampa (0..100% abertura): fechada enquanto o cooler
 * segura abaixo de SERVO_START_COOLER_PCT, abre proporcionalmente acima disso,
 * e abre 100% em qualquer falha térmica (exaustão de emergência). */
float safety_servo_cmd(safety_fault_t fault, float cooler_pct);

/* Controlador de servo 360 deg (rotação contínua, parado em SERVO_STOP_US):
 * abre por tempo fixo com cooler >= 70% (ou falha térmica) e fecha até o fim
 * de curso (door_open == false) ou timeout quando cooler <= 55%. */
typedef enum {
    SERVO360_CLOSED  = 0,
    SERVO360_OPENING = 1,
    SERVO360_OPEN    = 2,
    SERVO360_CLOSING = 3
} servo360_phase_t;

typedef struct {
    servo360_phase_t phase;
    uint16_t         elapsed_ms;
    uint16_t         pulse_us;
    uint8_t          opening_pct;
} servo360_ctrl_t;

void     servo360_init(servo360_ctrl_t *c);
uint16_t servo360_step(servo360_ctrl_t *c, safety_fault_t fault,
                       float cooler_pct, bool door_open, uint16_t dt_ms);

#endif /* SAFETY_H */
