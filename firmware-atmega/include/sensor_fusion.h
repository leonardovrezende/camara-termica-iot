#ifndef SENSOR_FUSION_H
#define SENSOR_FUSION_H

#include <stdbool.h>
#include <stdint.h>

/* Redundância na entrada: dois LM35 lado a lado (A0 e A2) formam uma única
 * temperatura para o PID e a segurança.
 *   - os dois válidos ...................... média
 *   - divergência > FUSION_DIVERGE_C por 1 s  maior leitura (lado seguro) + aviso
 *   - um fora da faixa física ............... só o outro (sai da conta na hora)
 *   - os dois fora .......................... FUSION_INVALID_C (safety declara falha)
 * Bits de fusion_flags() (17º campo da telemetria): */
#define FUSION_S1_FAIL  0x01U  /* LM35 1 (A0) declarado falho */
#define FUSION_S2_FAIL  0x02U  /* LM35 2 (A2) declarado falho */
#define FUSION_DIVERGE  0x04U  /* leituras válidas, mas discrepantes */

#define FUSION_INVALID_C (-99.0f)

typedef struct {
    uint8_t bad_count[2];  /* leituras fora da faixa consecutivas */
    uint8_t good_count[2]; /* leituras válidas consecutivas durante a falha */
    bool    failed[2];
    uint8_t div_count;     /* leituras discrepantes consecutivas */
    bool    diverging;
} fusion_state_t;

void    fusion_init(fusion_state_t *f);
float   fusion_update(fusion_state_t *f, float t1_c, float t2_c);
uint8_t fusion_flags(const fusion_state_t *f);

#endif /* SENSOR_FUSION_H */
