#ifndef PID_H
#define PID_H

#include <stdbool.h>

typedef struct {
    /* Ganhos e alvo */
    float kp;
    float ki;
    float kd;
    float setpoint;

    /* Limites de saída */
    float out_min;
    float out_max;

    /* Filtro da derivada */
    float d_alpha;

    /* Estado interno */
    float integral;
    float prev_error;
    float d_filtered;
    bool  initialized;

    /* Últimos termos calculados (exibidos no LCD e no Dashboard Web) */
    float last_error;
    float term_p;
    float term_i;
    float term_d;
    float output;
} pid_ctrl_t;

void  pid_init(pid_ctrl_t *pid, float kp, float ki, float kd, float setpoint);
void  pid_reset(pid_ctrl_t *pid);
void  pid_reset_integral(pid_ctrl_t *pid);
void  pid_set_gains(pid_ctrl_t *pid, float kp, float ki, float kd);
void  pid_set_setpoint(pid_ctrl_t *pid, float setpoint);
float pid_compute(pid_ctrl_t *pid, float measured_c, float dt_sec);

#endif /* PID_H */
