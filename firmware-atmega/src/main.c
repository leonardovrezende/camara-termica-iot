#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "scheduler.h"
#include "uart.h"
#include "pid.h"
#include "adc.h"
#include "actuators.h"
#include "lcd.h"
#include "encoder.h"
#include "menu.h"
#include "eeprom_cfg.h"
#include "protocol.h"
#include "plant_sim.h"

/* Estado global do sistema */
static pid_ctrl_t   g_pid;
static menu_state_t g_menu;
static plant_sim_t  g_sim;

static float   g_temp_c       = 25.0f;
static uint8_t g_heater_cmd   = DEFAULT_HEATER_PCT;
static bool    g_sim_mode     = (DEFAULT_SIM_MODE != 0U);
static bool    g_sim_door     = false;
static bool    g_door_open    = false;
static bool    g_send_now     = false;
static uint8_t g_saved_banner = 0;

static void save_current_config(void) {
    persisted_cfg_t cfg;
    cfg.kp         = g_pid.kp;
    cfg.ki         = g_pid.ki;
    cfg.kd         = g_pid.kd;
    cfg.setpoint   = g_pid.setpoint;
    cfg.heater_pct = g_heater_cmd;
    cfg.sim_mode   = g_sim_mode ? 1U : 0U;
    eeprom_cfg_save(&cfg);
    g_saved_banner = 8U; /* ~1.6 s no LCD (8 * 200 ms) */
}

static void send_telemetry_frame(void) {
    char tx[112];
    proto_format_telemetry(tx, (uint8_t)sizeof(tx),
                           g_temp_c,
                           &g_pid,
                           actuators_get_cooler_pct(),
                           actuators_get_servo_deg(),
                           actuators_get_heater_pct(),
                           g_door_open,
                           g_sim_mode);
    uart_puts(tx);
}

static uint8_t map_pid_to_servo_deg(float out_pct, bool door_open) {
    if (door_open) {
        /* Porta aberta: abre damper totalmente para aliviar calor */
        return SERVO_OPEN_DEG;
    }
    if (out_pct < 0.0f) out_pct = 0.0f;
    if (out_pct > 100.0f) out_pct = 100.0f;
    float span = (float)(SERVO_OPEN_DEG - SERVO_CLOSED_DEG);
    return (uint8_t)((float)SERVO_CLOSED_DEG + (span * out_pct) / 100.0f + 0.5f);
}

/* Tarefa 10 ms: debounce de botão, fim de curso e leitura do encoder */
static void task_inputs(void) {
    inputs_poll_10ms();

    int8_t steps   = encoder_take_steps();
    bool   press   = encoder_take_press();
    bool   lpress  = encoder_take_long_press();

    if (steps != 0 || press || lpress) {
        menu_handle_input(&g_menu, steps, press, lpress, &g_pid, &g_heater_cmd, &g_sim_mode);
        if (g_menu.save_requested) {
            g_menu.save_requested = false;
            save_current_config();
        }
        g_send_now = true;
    }
}

/* Tarefa 100 ms (10 Hz): leitura de temperatura, PID e acionamento dos atuadores */
static void task_control(void) {
    g_door_open = g_sim_mode ? g_sim_door : door_is_open();

    /* Segurança térmica: se a porta abrir, desliga o resistor de 25W */
    uint8_t eff_heater = g_door_open ? 0U : g_heater_cmd;
    actuators_set_heater_pct(eff_heater);

    if (g_sim_mode) {
        g_temp_c = plant_sim_step(&g_sim,
                                  eff_heater,
                                  actuators_get_cooler_pct(),
                                  actuators_get_servo_deg(),
                                  g_door_open,
                                  PID_DT_SEC);
    } else {
        g_temp_c = adc_read_lm35_c();
    }

    float out_pct = pid_compute(&g_pid, g_temp_c, PID_DT_SEC);
    actuators_set_cooler_pct(out_pct);
    actuators_set_servo_deg(map_pid_to_servo_deg(out_pct, g_door_open));
}

/* Tarefa 200 ms (5 Hz): atualização do LCD 16x2 (com cache anti-flicker) */
static void task_lcd(void) {
    if (g_saved_banner > 0U) {
        g_saved_banner--;
        lcd_print_line(0U, "  CONFIG SALVA  ");
        lcd_print_line(1U, "   NA EEPROM!   ");
        return;
    }

    char line0[17];
    char line1[17];
    menu_telemetry_t tel;
    tel.temp_c     = g_temp_c;
    tel.cooler_pct = actuators_get_cooler_pct();
    tel.servo_deg  = actuators_get_servo_deg();
    tel.heater_pct = actuators_get_heater_pct();
    tel.door_open  = g_door_open;
    tel.sim_mode   = g_sim_mode;

    menu_format_lines(&g_menu, &g_pid, &tel, line0, line1);
    lcd_print_line(0U, line0);
    lcd_print_line(1U, line1);
    g_menu.dirty = false;
}

/* Tarefa 500 ms (2 Hz): envio periódico de telemetria para o ESP32 */
static void task_telemetry(void) {
    send_telemetry_frame();
    g_send_now = false;
}

static void process_uart_commands(void) {
    char rx_line[96];
    char tx_resp[48];

    while (uart_readline(rx_line, (uint8_t)sizeof(rx_line))) {
        proto_cmd_t cmd;
        if (!proto_parse_command(rx_line, &cmd)) {
            proto_format_err(tx_resp, (uint8_t)sizeof(tx_resp), "BAD_CMD");
            uart_puts(tx_resp);
            continue;
        }

        switch (cmd.type) {
            case PROTO_CMD_PING:
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "PONG");
                uart_puts(tx_resp);
                break;

            case PROTO_CMD_SET_KP:
                pid_set_gains(&g_pid, cmd.val1, g_pid.ki, g_pid.kd);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "KP");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SET_KI:
                pid_set_gains(&g_pid, g_pid.kp, cmd.val1, g_pid.kd);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "KI");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SET_KD:
                pid_set_gains(&g_pid, g_pid.kp, g_pid.ki, cmd.val1);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "KD");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SET_SP:
                pid_set_setpoint(&g_pid, cmd.val1);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "SP");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SET_PID:
                pid_set_gains(&g_pid, cmd.val1, cmd.val2, cmd.val3);
                pid_set_setpoint(&g_pid, cmd.val4);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "PID");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SET_HEATER: {
                float h = cmd.val1;
                if (h < 0.0f) h = 0.0f;
                if (h > 100.0f) h = 100.0f;
                g_heater_cmd = (uint8_t)(h + 0.5f);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "HEAT");
                uart_puts(tx_resp);
                g_send_now = true;
                break;
            }

            case PROTO_CMD_SET_SIM:
                g_sim_mode = (cmd.val1 >= 0.5f);
                if (g_sim_mode) {
                    plant_sim_init(&g_sim, 25.0f);
                }
                pid_reset(&g_pid);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "SIM");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SET_DOOR:
                g_sim_door = (cmd.val1 >= 0.5f);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "DOOR");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_RESET_I:
                pid_reset_integral(&g_pid);
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "RESET_I");
                uart_puts(tx_resp);
                g_send_now = true;
                break;

            case PROTO_CMD_SAVE:
                save_current_config();
                proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "SAVE");
                uart_puts(tx_resp);
                break;

            default:
                proto_format_err(tx_resp, (uint8_t)sizeof(tx_resp), "UNKNOWN");
                uart_puts(tx_resp);
                break;
        }
    }

    if (g_send_now) {
        send_telemetry_frame();
        g_send_now = false;
    }
}

int main(void) {
    /* 1. Inicialização de periféricos bare metal */
    uart_init(UART_BAUD);
    adc_init();
    actuators_init();
    inputs_init();
    lcd_init();

    lcd_print_line(0U, " CAMARA TERMICA ");
    lcd_print_line(1U, "  IoT PID v1.0  ");

    /* 2. Carrega configuração persistida na EEPROM (ou defaults) */
    persisted_cfg_t cfg;
    if (eeprom_cfg_load(&cfg)) {
        pid_init(&g_pid, cfg.kp, cfg.ki, cfg.kd, cfg.setpoint);
        g_heater_cmd = (cfg.heater_pct <= 100U) ? cfg.heater_pct : DEFAULT_HEATER_PCT;
#if DEFAULT_SIM_MODE
        g_sim_mode = true;
#else
        g_sim_mode = (cfg.sim_mode != 0U);
#endif
    } else {
        pid_init(&g_pid, DEFAULT_KP, DEFAULT_KI, DEFAULT_KD, DEFAULT_SP_C);
        g_heater_cmd = DEFAULT_HEATER_PCT;
        g_sim_mode   = (DEFAULT_SIM_MODE != 0U);
    }

    plant_sim_init(&g_sim, 25.0f);
    menu_init(&g_menu);

    /* 3. Time-Triggered Scheduler (Timer0 = 1 ms) — fases defasadas para evitar picos */
    scheduler_init();
    scheduler_add(task_inputs,    INPUT_PERIOD_MS,     2U);
    scheduler_add(task_control,   PID_PERIOD_MS,       5U);
    scheduler_add(task_lcd,       LCD_PERIOD_MS,      15U);
    scheduler_add(task_telemetry, TELEMETRY_PERIOD_MS, 25U);

    sei();

    char boot_msg[48];
    proto_format_ack(boot_msg, (uint8_t)sizeof(boot_msg), "BOOT_OK");
    uart_puts(boot_msg);

    /* 4. Loop cooperativo principal */
    while (1) {
        process_uart_commands();
        scheduler_dispatch();
    }

    return 0;
}
