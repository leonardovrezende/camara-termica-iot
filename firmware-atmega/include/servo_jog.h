#ifndef SERVO_JOG_H
#define SERVO_JOG_H

#include <stdbool.h>
#include <stdint.h>

/* Servo da tampa TowerPro MG996R 360 deg (rotação contínua) em passos calibrados.
 * Cada passo gira SERVO_STEP_MS no sentido pedido e pausa SERVO_STEP_GAP_MS parado.
 * O controle automático acopla o servo ao PID: abre SERVO_OPEN_STEPS (+3) quando
 * cooler >= 70% ou em falha térmica, e fecha 1 passo por vez quando cooler <= 55%
 * até o fim de curso indicar tampa fechada (door_open == false) ou atingir
 * SERVO_CLOSE_MAX_STEPS (5). Comandos manuais (dashboard/encoder) seguem ativos. */
typedef enum {
    SERVO_AUTO_CLOSED  = 0,
    SERVO_AUTO_OPEN    = 1,
    SERVO_AUTO_CLOSING = 2
} servo_auto_state_t;

typedef struct {
    int8_t             queued;       /* passos pedidos que ainda não começaram (+ abre, - fecha) */
    int8_t             dir;          /* passo em andamento: +1, -1 ou 0 */
    uint16_t           run_ms;       /* giro restante do passo em andamento */
    uint16_t           gap_ms;       /* pausa restante antes do próximo passo */
    uint16_t           angle_deg;    /* ângulo estimado 0..359 (re-zerado no fim de curso) */
    uint16_t           pulse_us;     /* pulso do próximo intervalo */
    servo_auto_state_t auto_state;   /* estado do controle automático da tampa */
    uint8_t            closing_left; /* passos restantes de fechamento automático */
} servo_jog_t;

void servo_jog_init(servo_jog_t *j);

/* Soma passos à fila (o sinal é o sentido). Passos opostos se cancelam e o total
 * pendente fica limitado a +-SERVO_JOG_MAX_PENDING. */
void servo_jog_add(servo_jog_t *j, int16_t steps);

/* Controle automático acoplado ao PID e à segurança (chamado a cada 100 ms em task_control).
 * Retorna true se houve mudança de estado ou re-zeragem de ângulo (para atualizar telemetria). */
bool servo_jog_auto_update(servo_jog_t *j, bool thermal_fault,
                           float cooler_pct, bool door_open);

/* Chamado a cada dt_ms (SERVO_PERIOD_MS): devolve o pulso (us) do próximo intervalo. */
uint16_t servo_jog_update(servo_jog_t *j, uint16_t dt_ms);

/* Passos ainda não concluídos, incluindo o que está girando (com sinal). */
int8_t servo_jog_pending(const servo_jog_t *j);

#endif /* SERVO_JOG_H */
