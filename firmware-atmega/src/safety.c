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

safety_outputs_t safety_resolve(safety_fault_t fault,
                                bool door_open,
                                uint8_t heater_cmd_pct,
                                float pid_out_pct) {
    safety_outputs_t o;

    if (fault != SAFETY_OK) {
        /* Falha: desliga a lâmpada e força ventilação máxima */
        o.heater_pct = 0U;
        o.cooler_pct = 100.0f;
        o.servo_deg  = SERVO_OPEN_DEG;
        return o;
    }

    if (pid_out_pct < 0.0f) pid_out_pct = 0.0f;
    if (pid_out_pct > 100.0f) pid_out_pct = 100.0f;

    o.heater_pct = (heater_cmd_pct > 100U) ? 100U : heater_cmd_pct;
    o.cooler_pct = pid_out_pct;

    if (door_open) {
        /* Porta aberta: desliga a carga térmica e abre o damper */
        o.heater_pct = 0U;
        o.servo_deg  = SERVO_OPEN_DEG;
    } else {
        float span  = (float)(SERVO_OPEN_DEG - SERVO_CLOSED_DEG);
        o.servo_deg = (uint8_t)((float)SERVO_CLOSED_DEG + (span * pid_out_pct) / 100.0f + 0.5f);
    }
    return o;
}
