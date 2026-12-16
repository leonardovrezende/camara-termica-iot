#include "servo_jog.h"
#include "config.h"

void servo_jog_init(servo_jog_t *j) {
    j->queued       = 0;
    j->dir          = 0;
    j->run_ms       = 0U;
    j->gap_ms       = 0U;
    j->angle_deg    = 0U;
    j->pulse_us     = SERVO_STOP_US;
    j->auto_state   = SERVO_AUTO_CLOSED;
    j->closing_left = 0U;
}

bool servo_jog_auto_update(servo_jog_t *j, bool thermal_fault,
                           float cooler_pct, bool door_open) {
    bool want_open  = thermal_fault || (cooler_pct >= SERVO_AUTO_OPEN_COOLER_PCT);
    bool want_close = (!thermal_fault) && (cooler_pct <= SERVO_AUTO_CLOSE_COOLER_PCT);

    switch (j->auto_state) {
        case SERVO_AUTO_CLOSED:
            if (want_open) {
                j->auto_state   = SERVO_AUTO_OPEN;
                j->closing_left = 0U;
                servo_jog_add(j, SERVO_OPEN_STEPS);
                return true;
            }
            return false;

        case SERVO_AUTO_OPEN:
            if (want_close) {
                j->auto_state   = SERVO_AUTO_CLOSING;
                j->closing_left = SERVO_CLOSE_MAX_STEPS;
                if (!door_open) {
                    j->auto_state   = SERVO_AUTO_CLOSED;
                    j->closing_left = 0U;
                    j->angle_deg    = 0U;
                    return true;
                }
                if (j->dir == 0 && j->gap_ms == 0U && j->queued == 0) {
                    j->closing_left--;
                    servo_jog_add(j, -1);
                    return true;
                }
            }
            return false;

        case SERVO_AUTO_CLOSING:
            if (want_open) {
                uint8_t moved = (uint8_t)(SERVO_CLOSE_MAX_STEPS - j->closing_left);
                if (moved > (uint8_t)SERVO_OPEN_STEPS) moved = (uint8_t)SERVO_OPEN_STEPS;
                j->auto_state   = SERVO_AUTO_OPEN;
                j->closing_left = 0U;
                if (moved > 0U) {
                    servo_jog_add(j, (int16_t)moved);
                }
                return true;
            }
            if (!door_open) {
                /* Fim de curso fechou: para imediatamente e re-zera o ângulo */
                if (j->queued < 0) j->queued = 0;
                j->auto_state   = SERVO_AUTO_CLOSED;
                j->closing_left = 0U;
                j->angle_deg    = 0U;
                return true;
            }
            /* Só manda o próximo passo depois da pausa para o debounce de 30 ms assentar */
            if (j->dir == 0 && j->gap_ms == 0U && j->queued == 0) {
                if (j->closing_left == 0U) {
                    j->auto_state = SERVO_AUTO_CLOSED;
                    return true;
                }
                j->closing_left--;
                servo_jog_add(j, -1);
                return true;
            }
            return false;
    }

    return false;
}

void servo_jog_add(servo_jog_t *j, int16_t steps) {
    if (steps > 1000) steps = 1000;
    if (steps < -1000) steps = -1000;
    int16_t total = (int16_t)j->queued + (int16_t)j->dir + steps;
    if (total > SERVO_JOG_MAX_PENDING) total = SERVO_JOG_MAX_PENDING;
    if (total < -SERVO_JOG_MAX_PENDING) total = -SERVO_JOG_MAX_PENDING;
    j->queued = (int8_t)(total - j->dir);
}

int8_t servo_jog_pending(const servo_jog_t *j) {
    return (int8_t)(j->queued + j->dir);
}

uint16_t servo_jog_update(servo_jog_t *j, uint16_t dt_ms) {
    if (j->dir != 0) {
        /* Passo em andamento: ao terminar, soma o ângulo e começa a pausa parado */
        j->run_ms = (j->run_ms > dt_ms) ? (uint16_t)(j->run_ms - dt_ms) : 0U;
        if (j->run_ms == 0U) {
            int16_t a = (int16_t)((int16_t)j->angle_deg + (int16_t)j->dir * (int16_t)SERVO_STEP_DEG);
            a = (int16_t)(a % 360);
            if (a < 0) a = (int16_t)(a + 360);
            j->angle_deg = (uint16_t)a;
            j->dir       = 0;
            j->gap_ms    = SERVO_STEP_GAP_MS;
        }
    } else if (j->gap_ms > 0U) {
        j->gap_ms = (j->gap_ms > dt_ms) ? (uint16_t)(j->gap_ms - dt_ms) : 0U;
    }

    if (j->dir == 0 && j->gap_ms == 0U && j->queued != 0) {
        j->dir    = (j->queued > 0) ? 1 : -1;
        j->queued = (int8_t)(j->queued - j->dir);
        j->run_ms = SERVO_STEP_MS;
    }

    j->pulse_us = (j->dir > 0) ? SERVO_POS_US : (j->dir < 0) ? SERVO_NEG_US : SERVO_STOP_US;
    return j->pulse_us;
}
