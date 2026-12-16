#include "safety.h"
#include "config.h"

void safety_init(safety_state_t *s) {
    s->fault      = SAFETY_OK;
    s->bad_count  = 0U;
    s->good_count = 0U;
    s->hot_count  = 0U;
}

safety_fault_t safety_update(safety_state_t *s, float temp_c) {
    bool sensor_bad = (temp_c < SAFETY_SENSOR_MIN_C) || (temp_c > SAFETY_SENSOR_MAX_C);

    if (sensor_bad) {
        s->good_count = 0U;
        s->hot_count  = 0U;
        if (s->bad_count < 255U) s->bad_count++;
        if (s->bad_count >= SAFETY_FAULT_SAMPLES) {
            s->fault = SAFETY_SENSOR_FAULT;
        }
        return s->fault;
    }
    s->bad_count = 0U;

    /* Falha de sensor só é liberada após várias leituras plausíveis seguidas
     * (mau contato intermitente não deve religar a lâmpada). */
    if (s->fault == SAFETY_SENSOR_FAULT) {
        if (s->good_count < 255U) s->good_count++;
        if (s->good_count < SAFETY_RECOVER_SAMPLES) {
            return s->fault;
        }
        s->fault      = SAFETY_OK;
        s->good_count = 0U;
    }

    if (temp_c >= SAFETY_OVERTEMP_C) {
        if (s->hot_count < 255U) s->hot_count++;
        if (s->hot_count >= SAFETY_FAULT_SAMPLES) {
            s->fault = SAFETY_OVERTEMP;
        }
    } else {
        s->hot_count = 0U;
        if (s->fault == SAFETY_OVERTEMP && temp_c <= SAFETY_OVERTEMP_CLEAR_C) {
            s->fault = SAFETY_OK;
        }
    }
    return s->fault;
}

float safety_cooler_cmd(safety_fault_t fault, float pid_out_pct) {
    if (fault != SAFETY_OK) {
        return 100.0f;
    }
    if (pid_out_pct < 0.0f) return 0.0f;
    if (pid_out_pct > 100.0f) return 100.0f;
    return pid_out_pct;
}

void servo360_init(servo360_ctrl_t *c) {
    c->phase       = SERVO360_STOPPED;
    c->pos_ms      = 0U;
    c->closing_ms  = 0U;
    c->pulse_us    = SERVO_STOP_US;
    c->target_pct  = 0U;
    c->opening_pct = 0U;
    c->close_req   = false;
}

bool servo360_set_target(servo360_ctrl_t *c, safety_fault_t fault, int16_t target_pct) {
    if (target_pct < 0) target_pct = 0;
    if (target_pct > 100) target_pct = 100;
    if (fault != SAFETY_OK && target_pct < 100) {
        return false;  /* a segurança mantém a tampa aberta */
    }
    c->target_pct = (uint8_t)target_pct;
    c->close_req  = (target_pct == 0);
    return true;
}

uint16_t servo360_step(servo360_ctrl_t *c, safety_fault_t fault, bool lid_open, uint16_t dt_ms) {
    /* 1. Integra o giro do intervalo anterior na estimativa de abertura */
    if (c->phase == SERVO360_OPENING) {
        uint32_t pos = (uint32_t)c->pos_ms + dt_ms;
        c->pos_ms = (pos > SERVO_OPEN_TRAVEL_MS) ? SERVO_OPEN_TRAVEL_MS : (uint16_t)pos;
    } else if (c->phase == SERVO360_CLOSING) {
        c->pos_ms = (c->pos_ms > dt_ms) ? (uint16_t)(c->pos_ms - dt_ms) : 0U;
        uint32_t closing = (uint32_t)c->closing_ms + dt_ms;
        c->closing_ms = (closing > 0xFFFFUL) ? 0xFFFFU : (uint16_t)closing;
        if (!lid_open) {
            c->pos_ms = 0U;  /* fim de curso: tampa fechada é a referência de zero */
        }
    }

    /* 2. Segurança térmica: abre 100% e mantém o alvo até um comando manual depois da falha */
    if (fault != SAFETY_OK) {
        c->target_pct = 100U;
        c->close_req  = false;
    }
    uint16_t target_ms = (uint16_t)(((uint32_t)c->target_pct * SERVO_OPEN_TRAVEL_MS) / 100UL);

    /* 3. Fechamento total: gira até o fim de curso, limitado pelo timeout. Sem pedido de
     *    fechar e com a estimativa em 0, nunca gira (ex.: tampa aberta à mão). */
    bool full_close = false;
    if (target_ms == 0U && lid_open) {
        if (c->phase == SERVO360_CLOSING) {
            full_close = (c->closing_ms < SERVO_CLOSE_TIMEOUT_MS);
        } else {
            full_close = (c->pos_ms > 0U) || c->close_req;
        }
    }
    c->close_req = false;

    /* 4. Próximo intervalo: abre, fecha ou para. Diferenças de até meio passo contam como
     *    alvo atingido (evita oscilar em alvos fora da resolução de dt_ms). */
    int32_t diff = (int32_t)target_ms - (int32_t)c->pos_ms;
    int32_t half = (int32_t)(dt_ms / 2U);
    servo360_phase_t next;
    if (full_close || diff < -half) {
        next = SERVO360_CLOSING;
    } else if (diff > half) {
        next = SERVO360_OPENING;
    } else {
        c->pos_ms = target_ms;
        next = SERVO360_STOPPED;
    }

    if (next != SERVO360_CLOSING || c->phase != SERVO360_CLOSING) {
        c->closing_ms = 0U;
    }
    c->phase    = next;
    c->pulse_us = (next == SERVO360_OPENING) ? SERVO_OPEN_US
                : (next == SERVO360_CLOSING) ? SERVO_CLOSE_US
                : SERVO_STOP_US;
    c->opening_pct = (uint8_t)(((uint32_t)c->pos_ms * 100UL + SERVO_OPEN_TRAVEL_MS / 2U) /
                               SERVO_OPEN_TRAVEL_MS);
    return c->pulse_us;
}
