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

#endif /* SAFETY_H */
