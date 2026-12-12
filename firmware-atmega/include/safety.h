#ifndef SAFETY_H
#define SAFETY_H

#include <stdbool.h>
#include <stdint.h>

/* Códigos de falha (também enviados como 16º campo da telemetria) */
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

typedef struct {
    uint8_t heater_pct;
    float   cooler_pct;
    uint8_t servo_deg;
} safety_outputs_t;

void           safety_init(safety_state_t *s);
safety_fault_t safety_update(safety_state_t *s, float temp_c);

/* Decide o comando final dos atuadores a partir da falha ativa, da porta,
 * da carga pedida pelo usuário e da saída do PID (0..100%). */
safety_outputs_t safety_resolve(safety_fault_t fault,
                                bool door_open,
                                uint8_t heater_cmd_pct,
                                float pid_out_pct);

#endif /* SAFETY_H */
