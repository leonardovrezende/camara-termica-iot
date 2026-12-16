#ifndef SERVO_JOG_H
#define SERVO_JOG_H

#include <stdint.h>

/* Servo da tampa TowerPro MG996R 360 deg (rotação contínua) comandado em passos manuais.
 * O servo contínuo não informa a posição: o pulso escolhe só o sentido e a velocidade.
 * Cada passo é um giro de duração fixa (SERVO_STEP_MS) no sentido pedido, seguido de uma
 * pausa parado (SERVO_STEP_GAP_MS), para que todo passo parta do repouso e gire o mesmo
 * ângulo (~SERVO_STEP_DEG). O ângulo guardado é só a soma dos passos (estimativa).
 * Só o comando manual move o servo: setas do dashboard ou giro do encoder na tela SERVO. */
typedef struct {
    int8_t   queued;     /* passos pedidos que ainda não começaram (+ positivo, - negativo) */
    int8_t   dir;        /* passo em andamento: +1, -1 ou 0 */
    uint16_t run_ms;     /* giro restante do passo em andamento */
    uint16_t gap_ms;     /* pausa restante antes do próximo passo */
    uint16_t angle_deg;  /* ângulo estimado 0..359 (soma dos passos) */
    uint16_t pulse_us;   /* pulso do próximo intervalo */
} servo_jog_t;

void servo_jog_init(servo_jog_t *j);

/* Soma passos à fila (o sinal é o sentido). Passos opostos se cancelam e o total
 * pendente fica limitado a +-SERVO_JOG_MAX_PENDING. */
void servo_jog_add(servo_jog_t *j, int16_t steps);

/* Chamado a cada dt_ms (SERVO_PERIOD_MS): devolve o pulso (us) do próximo intervalo. */
uint16_t servo_jog_update(servo_jog_t *j, uint16_t dt_ms);

/* Passos ainda não concluídos, incluindo o que está girando (com sinal). */
int8_t servo_jog_pending(const servo_jog_t *j);

#endif /* SERVO_JOG_H */
