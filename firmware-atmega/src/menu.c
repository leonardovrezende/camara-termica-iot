#include "menu.h"
#include "config.h"
#include "safety.h"
#include "sensor_fusion.h"
#include "fan_monitor.h"
#include <string.h>

static void pad16(char out[17]) {
    uint8_t i = (uint8_t)strlen(out);
    while (i < 16U) {
        out[i++] = ' ';
    }
    out[16] = '\0';
}

static uint8_t put_str(char *buf, uint8_t pos, const char *s) {
    while (*s && pos < 16U) {
        buf[pos++] = *s++;
    }
    buf[pos] = '\0';
    return pos;
}

static uint8_t put_int(char *buf, uint8_t pos, int32_t v) {
    char tmp[10];
    uint8_t n = 0;
    if (v < 0 && pos < 16U) {
        buf[pos++] = '-';
        v = -v;
    }
    uint32_t uv = (uint32_t)v;
    do {
        tmp[n++] = (char)('0' + (uv % 10UL));
        uv /= 10UL;
    } while (uv > 0UL && n < sizeof(tmp));
    while (n > 0U && pos < 16U) {
        buf[pos++] = tmp[--n];
    }
    buf[pos] = '\0';
    return pos;
}

static uint8_t put_fixed(char *buf, uint8_t pos, float v, uint8_t decimals, bool show_plus) {
    bool neg = (v < 0.0f);
    if (neg) v = -v;
    uint32_t scale = (decimals == 2U) ? 100UL : 10UL;
    uint32_t s = (uint32_t)(v * (float)scale + 0.5f);
    if (neg && s > 0UL) {
        if (pos < 16U) buf[pos++] = '-';
    } else if (show_plus) {
        if (pos < 16U) buf[pos++] = '+';
    }
    pos = put_int(buf, pos, (int32_t)(s / scale));
    if (pos < 16U) buf[pos++] = '.';
    uint32_t f = s % scale;
    if (decimals == 2U) {
        if (pos < 16U) buf[pos++] = (char)('0' + (f / 10UL));
        if (pos < 16U) buf[pos++] = (char)('0' + (f % 10UL));
    } else {
        if (pos < 16U) buf[pos++] = (char)('0' + f);
    }
    buf[pos] = '\0';
    return pos;
}

void menu_init(menu_state_t *m) {
    m->screen         = MENU_SCREEN_STATUS;
    m->editing        = false;
    m->dirty          = true;
    m->save_requested = false;
}

static bool screen_is_editable(menu_screen_t s) {
    return s >= MENU_SCREEN_EDIT_SP && s <= MENU_SCREEN_EDIT_SIM;
}

void menu_handle_input(menu_state_t *m,
                       int8_t enc_steps,
                       bool short_press,
                       bool long_press,
                       pid_ctrl_t *pid,
                       bool *sim_mode) {
    if (long_press) {
        m->editing        = false;
        m->save_requested = true;
        m->dirty          = true;
        return;
    }

    if (short_press) {
        if (screen_is_editable(m->screen)) {
            m->editing = !m->editing;
        } else {
            m->screen = (menu_screen_t)((m->screen + 1U) % MENU_SCREEN_COUNT);
        }
        m->dirty = true;
    }

    if (enc_steps == 0) {
        return;
    }

    m->dirty = true;

    if (!m->editing) {
        int16_t next = (int16_t)m->screen + enc_steps;
        while (next < 0) next += MENU_SCREEN_COUNT;
        while (next >= (int16_t)MENU_SCREEN_COUNT) next -= MENU_SCREEN_COUNT;
        m->screen = (menu_screen_t)next;
        return;
    }

    switch (m->screen) {
        case MENU_SCREEN_EDIT_SP:
            pid_set_setpoint(pid, pid->setpoint + (float)enc_steps * 0.5f);
            break;
        case MENU_SCREEN_EDIT_KP:
            pid_set_gains(pid, pid->kp + (float)enc_steps * 0.5f, pid->ki, pid->kd);
            break;
        case MENU_SCREEN_EDIT_KI:
            pid_set_gains(pid, pid->kp, pid->ki + (float)enc_steps * 0.1f, pid->kd);
            break;
        case MENU_SCREEN_EDIT_KD:
            pid_set_gains(pid, pid->kp, pid->ki, pid->kd + (float)enc_steps * 0.25f);
            break;
        case MENU_SCREEN_EDIT_SIM:
            if (enc_steps != 0) {
                *sim_mode = !(*sim_mode);
            }
            break;
        default:
            break;
    }
}

void menu_format_lines(const menu_state_t *m,
                       const pid_ctrl_t *pid,
                       const menu_telemetry_t *tel,
                       char line0[17],
                       char line1[17]) {
    line0[0] = '\0';
    line1[0] = '\0';
    uint8_t p0 = 0, p1 = 0;

    switch (m->screen) {
        case MENU_SCREEN_STATUS:
            /* L0: "T:32.4C SP:30.0C" */
            p0 = put_str(line0, p0, "T:");
            p0 = put_fixed(line0, p0, tel->temp_c, 1, false);
            p0 = put_str(line0, p0, " SP:");
            p0 = put_fixed(line0, p0, pid->setpoint, 1, false);
            if (tel->sim_mode) {
                p0 = put_str(line0, p0, "S");
            }
            /* L1: "E:+2.4 F:45%   " (ou alerta de segurança) */
            if (tel->fault == SAFETY_SENSOR_FAULT) {
                put_str(line1, 0, "!! FALHA LM35 !!");
                break;
            }
            if (tel->fault == SAFETY_OVERTEMP) {
                put_str(line1, 0, "!! SOBRETEMP !! ");
                break;
            }
            if (tel->warn & WARN_FAN_STALL) {
                put_str(line1, 0, "!! COOLER PARADO");
                break;
            }
            /* Avisos da redundância (controle segue com o sensor válido / mais quente) */
            if (tel->warn & FUSION_S1_FAIL) {
                put_str(line1, 0, "!! LM35 1 FALHOU");
                break;
            }
            if (tel->warn & FUSION_S2_FAIL) {
                put_str(line1, 0, "!! LM35 2 FALHOU");
                break;
            }
            if (tel->warn & FUSION_DIVERGE) {
                put_str(line1, 0, "!! LM35 DIVERG !");
                break;
            }
            p1 = put_str(line1, p1, "E:");
            p1 = put_fixed(line1, p1, pid->last_error, 1, true);
            p1 = put_str(line1, p1, " F:");
            p1 = put_int(line1, p1, tel->cooler_pct);
            p1 = put_str(line1, p1, tel->door_open ? "!P" : "% ");
            break;

        case MENU_SCREEN_SENSORS: {
            /* L0: "1:26.1 2:26.4"  L1: "dif:0.3C OK" */
            p0 = put_str(line0, p0, "1:");
            p0 = put_fixed(line0, p0, tel->t1_c, 1, false);
            p0 = put_str(line0, p0, " 2:");
            p0 = put_fixed(line0, p0, tel->t2_c, 1, false);
            uint8_t failed = tel->warn & (FUSION_S1_FAIL | FUSION_S2_FAIL);
            if (failed == (FUSION_S1_FAIL | FUSION_S2_FAIL)) {
                put_str(line1, 0, "LM35 1 e 2 FALHA");
            } else if (failed == FUSION_S1_FAIL) {
                put_str(line1, 0, "LM35 1 FALHOU");
            } else if (failed == FUSION_S2_FAIL) {
                put_str(line1, 0, "LM35 2 FALHOU");
            } else {
                float diff = tel->t1_c - tel->t2_c;
                if (diff < 0.0f) diff = -diff;
                p1 = put_str(line1, p1, "dif:");
                p1 = put_fixed(line1, p1, diff, 1, false);
                p1 = put_str(line1, p1, (tel->warn & FUSION_DIVERGE) ? "C DIVERG" : "C OK");
            }
            break;
        }

        case MENU_SCREEN_PID_TERMS:
            /* L0: "P:+24.5 I:+8.2  " */
            p0 = put_str(line0, p0, "P:");
            p0 = put_fixed(line0, p0, pid->term_p, 1, true);
            p0 = put_str(line0, p0, " I:");
            p0 = put_fixed(line0, p0, pid->term_i, 1, true);
            /* L1: "D:-1.1  OUT:31% " */
            p1 = put_str(line1, p1, "D:");
            p1 = put_fixed(line1, p1, pid->term_d, 1, true);
            p1 = put_str(line1, p1, " O:");
            p1 = put_int(line1, p1, tel->cooler_pct);
            p1 = put_str(line1, p1, "%");
            break;

        case MENU_SCREEN_EDIT_SP:
            put_str(line0, 0, m->editing ? ">EDIT SETPOINT  " : " SETPOINT (C)   ");
            p1 = put_str(line1, p1, "SP: ");
            p1 = put_fixed(line1, p1, pid->setpoint, 1, false);
            p1 = put_str(line1, p1, " C");
            break;

        case MENU_SCREEN_EDIT_KP:
            put_str(line0, 0, m->editing ? ">EDIT GANHO Kp  " : " GANHO Kp       ");
            p1 = put_str(line1, p1, "Kp: ");
            p1 = put_fixed(line1, p1, pid->kp, 2, false);
            break;

        case MENU_SCREEN_EDIT_KI:
            put_str(line0, 0, m->editing ? ">EDIT GANHO Ki  " : " GANHO Ki       ");
            p1 = put_str(line1, p1, "Ki: ");
            p1 = put_fixed(line1, p1, pid->ki, 2, false);
            break;

        case MENU_SCREEN_EDIT_KD:
            put_str(line0, 0, m->editing ? ">EDIT GANHO Kd  " : " GANHO Kd       ");
            p1 = put_str(line1, p1, "Kd: ");
            p1 = put_fixed(line1, p1, pid->kd, 2, false);
            break;

        case MENU_SCREEN_EDIT_SIM:
            put_str(line0, 0, m->editing ? ">EDIT MODO SIM  " : " MODO SIMULACAO ");
            p1 = put_str(line1, p1, tel->sim_mode ? "SIMULADO (ON)" : "SENSOR LM35");
            break;

        default:
            break;
    }

    pad16(line0);
    pad16(line1);
}
