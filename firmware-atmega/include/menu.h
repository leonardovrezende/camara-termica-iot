#ifndef MENU_H
#define MENU_H

#include <stdbool.h>
#include <stdint.h>
#include "pid.h"

typedef enum {
    MENU_SCREEN_STATUS = 0,
    MENU_SCREEN_SENSORS,     /* LM35 1, LM35 2 e diferença */
    MENU_SCREEN_PID_TERMS,
    MENU_SCREEN_EDIT_SP,
    MENU_SCREEN_EDIT_KP,
    MENU_SCREEN_EDIT_KI,
    MENU_SCREEN_EDIT_KD,
    MENU_SCREEN_EDIT_SIM,
    MENU_SCREEN_COUNT
} menu_screen_t;

typedef struct {
    menu_screen_t screen;
    bool          editing;
    bool          dirty;
    bool          save_requested;
} menu_state_t;

typedef struct {
    float   temp_c;
    uint8_t cooler_pct;
    bool    door_open;
    bool    sim_mode;
    uint8_t fault;      /* safety_fault_t (0 = OK) */
    float   t1_c;       /* LM35 1 (A0) */
    float   t2_c;       /* LM35 2 (A2) */
    uint8_t warn;       /* bits FUSION_* (sensor_fusion.h) e WARN_FAN_STALL (fan_monitor.h) */
    uint16_t fan_rpm;   /* rotação medida pelo tacômetro */
} menu_telemetry_t;

void menu_init(menu_state_t *m);
void menu_handle_input(menu_state_t *m,
                       int8_t enc_steps,
                       bool short_press,
                       bool long_press,
                       pid_ctrl_t *pid,
                       bool *sim_mode);
void menu_format_lines(const menu_state_t *m,
                       const pid_ctrl_t *pid,
                       const menu_telemetry_t *tel,
                       char line0[17],
                       char line1[17]);

#endif /* MENU_H */
