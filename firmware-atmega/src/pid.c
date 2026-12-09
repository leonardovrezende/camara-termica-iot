#include "pid.h"
#include "config.h"

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void pid_init(pid_ctrl_t *pid, float kp, float ki, float kd, float setpoint) {
    pid->kp         = clampf(kp, KP_MIN, KP_MAX);
    pid->ki         = clampf(ki, KI_MIN, KI_MAX);
    pid->kd         = clampf(kd, KD_MIN, KD_MAX);
    pid->setpoint   = clampf(setpoint, SP_MIN_C, SP_MAX_C);
    pid->out_min    = 0.0f;
    pid->out_max    = 100.0f;
    pid->d_alpha    = PID_D_FILTER_ALPHA;
    pid_reset(pid);
}

void pid_reset(pid_ctrl_t *pid) {
    pid->integral    = 0.0f;
    pid->prev_error  = 0.0f;
    pid->d_filtered  = 0.0f;
    pid->initialized = false;
    pid->last_error  = 0.0f;
    pid->term_p      = 0.0f;
    pid->term_i      = 0.0f;
    pid->term_d      = 0.0f;
    pid->output      = 0.0f;
}

void pid_reset_integral(pid_ctrl_t *pid) {
    pid->integral = 0.0f;
    pid->term_i   = 0.0f;
}

void pid_set_gains(pid_ctrl_t *pid, float kp, float ki, float kd) {
    pid->kp = clampf(kp, KP_MIN, KP_MAX);
    pid->ki = clampf(ki, KI_MIN, KI_MAX);
    pid->kd = clampf(kd, KD_MIN, KD_MAX);
    if (pid->ki == 0.0f) {
        pid->integral = 0.0f;
        pid->term_i   = 0.0f;
    }
}

void pid_set_setpoint(pid_ctrl_t *pid, float setpoint) {
    pid->setpoint = clampf(setpoint, SP_MIN_C, SP_MAX_C);
}

float pid_compute(pid_ctrl_t *pid, float measured_c, float dt_sec) {
    if (dt_sec <= 0.0f) {
        return pid->output;
    }

    /* Controle de refrigeração: erro > 0 quando T > Setpoint -> aumenta cooler/damper */
    float error = measured_c - pid->setpoint;
    pid->last_error = error;

    /* Termo Proporcional: Kp * erro */
    float p = pid->kp * error;

    /* Termo Derivativo filtrado: Kd * d(erro)/dt */
    float raw_d = 0.0f;
    if (pid->initialized) {
        raw_d = (error - pid->prev_error) / dt_sec;
        pid->d_filtered = pid->d_alpha * raw_d + (1.0f - pid->d_alpha) * pid->d_filtered;
    } else {
        pid->d_filtered  = 0.0f;
        pid->initialized = true;
    }
    pid->prev_error = error;
    float d = pid->kd * pid->d_filtered;

    /* Termo Integral com anti-windup condicional (clamping):
     * Só integra se a saída não estiver saturada ou se o erro puxar para fora da saturação */
    float tentative_i = pid->integral + error * dt_sec;
    float i_term_now  = pid->ki * pid->integral;
    float pre_out     = p + i_term_now + d;

    bool sat_high = (pre_out >= pid->out_max) && (error > 0.0f);
    bool sat_low  = (pre_out <= pid->out_min) && (error < 0.0f);

    if (pid->ki > 0.0f && !sat_high && !sat_low) {
        float max_int = pid->out_max / pid->ki;
        float min_int = -max_int;
        pid->integral = clampf(tentative_i, min_int, max_int);
    }

    float i_term = pid->ki * pid->integral;
    float out    = clampf(p + i_term + d, pid->out_min, pid->out_max);

    pid->term_p = p;
    pid->term_i = i_term;
    pid->term_d = d;
    pid->output = out;
    return out;
}
