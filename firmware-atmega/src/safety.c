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

float safety_servo_cmd(safety_fault_t fault, float cooler_pct) {
    if (fault != SAFETY_OK) {
        return 100.0f;
    }
    if (cooler_pct <= SERVO_START_COOLER_PCT) {
        return 0.0f;
    }
    if (cooler_pct >= 100.0f) {
        return 100.0f;
    }
    return (cooler_pct - SERVO_START_COOLER_PCT) * 100.0f / (100.0f - SERVO_START_COOLER_PCT);
}
