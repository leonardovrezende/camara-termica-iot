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

/* Controle da tampa pelo servo MG996R 360 deg (rotação contínua, parado em SERVO_STOP_US).
 * A tampa só se move por comando manual (dashboard ou encoder) ou pela segurança térmica:
 * não há automação ligada ao cooler.
 * - O servo 360 não sabe a própria posição: a abertura é estimada pelo tempo de giro
 *   (SERVO_OPEN_TRAVEL_MS = 100%), e o fim de curso (tampa fechada) recalibra o zero.
 * - Alvo 0% gira para fechar até o fim de curso atuar (ou SERVO_CLOSE_TIMEOUT_MS).
 * - Falha térmica força o alvo em 100% e o mantém depois que a falha some: só o controle
 *   manual fecha a tampa de novo, e ele é recusado enquanto a falha durar. */
typedef enum {
    SERVO360_STOPPED = 0,
    SERVO360_OPENING = 1,
    SERVO360_CLOSING = 2
} servo360_phase_t;

typedef struct {
    servo360_phase_t phase;
    uint16_t         pos_ms;      /* abertura estimada (ms de giro no sentido de abrir) */
    uint16_t         closing_ms;  /* tempo girando para fechar no movimento atual */
    uint16_t         pulse_us;    /* pulso comandado para o próximo intervalo */
    uint8_t          target_pct;  /* alvo do controle manual (0..100%) */
    uint8_t          opening_pct; /* abertura estimada (0..100%) */
    bool             close_req;   /* fechar pedido: gira até o fim de curso mesmo com estimativa 0 */
} servo360_ctrl_t;

void servo360_init(servo360_ctrl_t *c);

/* Novo alvo manual (saturado em 0..100%). Recusado (false) durante falha térmica,
 * exceto 100%, porque a segurança mantém a tampa aberta. */
bool servo360_set_target(servo360_ctrl_t *c, safety_fault_t fault, int16_t target_pct);

/* Chamado a cada dt_ms (SERVO_PERIOD_MS). lid_open = fim de curso indica tampa aberta.
 * Devolve o pulso (us) para o próximo intervalo. */
uint16_t servo360_step(servo360_ctrl_t *c, safety_fault_t fault, bool lid_open, uint16_t dt_ms);

#endif /* SAFETY_H */
