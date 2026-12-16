#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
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
#include "safety.h"
#include "fan_monitor.h"

/* Estado global do sistema */
static pid_ctrl_t     g_pid;
static menu_state_t   g_menu;
static plant_sim_t    g_sim;
static safety_state_t  g_safety;
static servo360_ctrl_t g_servo;
static fan_monitor_t   g_fan;

static float    g_temp_c       = 25.0f;  /* LM35 (A0) ou planta simulada */
static uint16_t g_fan_rpm      = 0U;     /* tacômetro do cooler, atualizado a cada 1 s */
static uint8_t  g_fan_warn     = 0U;     /* WARN_FAN_STALL ou 0 */
static bool     g_sim_mode     = (DEFAULT_SIM_MODE != 0U);
static bool     g_sim_door     = false;
static bool     g_door_open    = false;
static bool     g_send_now     = false;
static uint8_t  g_saved_banner = 0;

static void save_current_config(void) {
    persisted_cfg_t cfg;
    cfg.kp         = g_pid.kp;
    cfg.ki         = g_pid.ki;
    cfg.kd         = g_pid.kd;
    cfg.setpoint   = g_pid.setpoint;
    eeprom_cfg_save(&cfg);
    g_saved_banner = 8U; /* ~1.6 s no LCD (8 * 200 ms) */
}

static void send_telemetry_frame(void) {
    char tx[128];
    proto_format_telemetry(tx, (uint8_t)sizeof(tx),
                           g_temp_c,
                           &g_pid,
                           actuators_get_cooler_pct(),
                           g_door_open,
                           g_sim_mode,
                           (uint8_t)g_safety.fault,
                           g_fan_warn,
                           g_fan_rpm,
                           actuators_get_servo_pct(),
                           g_servo.target_pct);
    uart_puts(tx);
}

/* Tarefa 10 ms: debounce de botão, fim de curso e leitura do encoder */
static void task_inputs(void) {
    inputs_poll_10ms();

    int8_t steps   = encoder_take_steps();
    bool   press   = encoder_take_press();
    bool   lpress  = encoder_take_long_press();

    if (steps != 0 || press || lpress) {
        uint8_t servo_target = g_servo.target_pct;
        menu_handle_input(&g_menu, steps, press, lpress, &g_pid, &g_sim_mode,
                          &servo_target, g_safety.fault != SAFETY_OK);
        if (g_menu.save_requested) {
            g_menu.save_requested = false;
            save_current_config();
        }
        if (g_menu.servo_requested) {
            g_menu.servo_requested = false;
            (void)servo360_set_target(&g_servo, g_safety.fault, (int16_t)servo_target);
        }
        g_send_now = true;
    }
}

/* Fim de curso da tampa. No modo SIM não há chave real: a tampa conta como aberta
 * quando a estimativa do servo é maior que zero ou quando a porta simulada está aberta. */
static bool lid_is_open(void) {
    if (g_sim_mode) {
        return g_sim_door || (g_servo.pos_ms > 0U);
    }
    return door_is_open();
}

/* Tarefa 20 ms (1 quadro de 50 Hz): controle manual da tampa pelo servo 360 deg.
 * Só o alvo manual (dashboard ou encoder) e a segurança térmica movem a tampa. */
static void task_servo(void) {
    bool lid_switch = g_sim_mode ? (g_servo.pos_ms > 0U) : door_is_open();
    uint16_t servo_us = servo360_step(&g_servo, g_safety.fault, lid_switch, SERVO_PERIOD_MS);
    actuators_set_servo_us(servo_us, g_servo.opening_pct);
}

/* Tarefa 100 ms (10 Hz): leitura de temperatura, PID e acionamento dos atuadores */
static void task_control(void) {
    g_door_open = lid_is_open();

    if (g_sim_mode) {
        g_temp_c = plant_sim_step(&g_sim,
                                  actuators_get_cooler_pct(),
                                  g_door_open,
                                  PID_DT_SEC);
    } else {
        g_temp_c = adc_read_lm35_c(LM35_ADC_CH);
    }

    /* Segurança térmica: falha do LM35 ou sobretemperatura (>= 75 C) forçam
     * cooler 100% aqui e tampa 100% aberta em task_servo(). */
    safety_fault_t fault = safety_update(&g_safety, g_temp_c);
    float out_pct = 0.0f;
    if (fault == SAFETY_OK) {
        out_pct = pid_compute(&g_pid, g_temp_c, PID_DT_SEC);
    } else {
        pid_reset(&g_pid);
    }

    actuators_set_cooler_pct(safety_cooler_cmd(fault, out_pct));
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
    tel.servo_pct  = actuators_get_servo_pct();
    tel.servo_target_pct = g_servo.target_pct;
    tel.door_open  = g_door_open;
    tel.sim_mode   = g_sim_mode;
    tel.fault      = (uint8_t)g_safety.fault;
    tel.warn       = g_fan_warn;
    tel.fan_rpm    = g_fan_rpm;

    menu_format_lines(&g_menu, &g_pid, &tel, line0, line1);
    lcd_print_line(0U, line0);
    lcd_print_line(1U, line1);
    g_menu.dirty = false;
}

/* Tarefa 1 s: rotação do cooler pelo tacômetro e detecção de cooler parado.
 * No modo SIM não há cooler real: a rotação é estimada a partir do comando. */
static void task_fan(void) {
    uint16_t pulses = actuators_take_tach_pulses();
    uint8_t  cmd    = actuators_get_cooler_pct();
    if (g_sim_mode) {
        g_fan_rpm = (cmd == 0U) ? 0U : (uint16_t)(1200U + 36U * cmd);
    } else {
        g_fan_rpm = fan_rpm_from_pulses(pulses, FAN_PERIOD_MS);
    }
    g_fan_warn = fan_monitor_update(&g_fan, cmd, g_fan_rpm);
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

            case PROTO_CMD_SET_SIM:
                g_sim_mode = (cmd.val1 >= 0.5f);
                if (g_sim_mode) {
                    plant_sim_init(&g_sim, 25.0f);
                }
                pid_reset(&g_pid);
                safety_init(&g_safety);
                fan_monitor_init(&g_fan);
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

            case PROTO_CMD_SET_SERVO: {
                /* Controle manual da tampa (dashboard). Recusado durante falha térmica.
                 * Satura antes de converter: valores enormes no terminal não estouram o int16. */
                float pct = cmd.val1;
                if (!(pct >= 0.0f)) pct = 0.0f;   /* também cobre NaN */
                if (pct > 100.0f) pct = 100.0f;
                if (servo360_set_target(&g_servo, g_safety.fault, (int16_t)(pct + 0.5f))) {
                    proto_format_ack(tx_resp, (uint8_t)sizeof(tx_resp), "SERVO");
                } else {
                    proto_format_err(tx_resp, (uint8_t)sizeof(tx_resp), "SERVO_FAULT");
                }
                uart_puts(tx_resp);
                g_send_now = true;
                break;
            }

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
    /* 0. Watchdog: guarda a causa do reset e desliga o WDT herdado antes das
     *    inicializações lentas (LCD ~60 ms). Religado logo antes do loop. */
    uint8_t reset_cause = MCUSR;
    MCUSR = 0U;
    wdt_disable();

    /* 1. Inicialização de periféricos bare metal */
    uart_init(UART_BAUD);
    adc_init();
    actuators_init();
    inputs_init();
    lcd_init();

    lcd_print_line(0U, " CAMARA TERMICA ");
    lcd_print_line(1U, "  IoT PID v2.0  ");

    /* 2. Carrega configuração persistida na EEPROM (ou defaults) */
    persisted_cfg_t cfg;
    if (eeprom_cfg_load(&cfg)) {
        pid_init(&g_pid, cfg.kp, cfg.ki, cfg.kd, cfg.setpoint);
    } else {
        pid_init(&g_pid, DEFAULT_KP, DEFAULT_KI, DEFAULT_KD, DEFAULT_SP_C);
    }
    /* Modo de boot vem só do build (make SIM=0/1), nunca da EEPROM */
    g_sim_mode = (DEFAULT_SIM_MODE != 0U);

    plant_sim_init(&g_sim, 25.0f);
    safety_init(&g_safety);
    servo360_init(&g_servo);
    fan_monitor_init(&g_fan);
    menu_init(&g_menu);

    /* 3. Time-Triggered Scheduler (Timer0 = 1 ms) — fases defasadas para evitar picos */
    scheduler_init();
    scheduler_add(task_inputs,    INPUT_PERIOD_MS,     2U);
    scheduler_add(task_control,   PID_PERIOD_MS,       5U);
    scheduler_add(task_lcd,       LCD_PERIOD_MS,      15U);
    scheduler_add(task_telemetry, TELEMETRY_PERIOD_MS, 25U);
    scheduler_add(task_fan,       FAN_PERIOD_MS,      45U);
    scheduler_add(task_servo,     SERVO_PERIOD_MS,     7U);

    sei();

    char boot_msg[48];
    proto_format_ack(boot_msg, (uint8_t)sizeof(boot_msg),
                     (reset_cause & (1U << WDRF)) ? "BOOT_WDT" : "BOOT_OK");
    uart_puts(boot_msg);

    uint8_t lcd_addr = lcd_get_addr();
    if (lcd_addr != 0U) {
        static const char hex[] = "0123456789ABCDEF";
        char lcd_tag[7] = { 'L', 'C', 'D', '_', hex[lcd_addr >> 4], hex[lcd_addr & 0x0FU], '\0' };
        proto_format_ack(boot_msg, (uint8_t)sizeof(boot_msg), lcd_tag);
    } else {
        proto_format_ack(boot_msg, (uint8_t)sizeof(boot_msg), "LCD_NONE");
    }
    uart_puts(boot_msg);

    /* 4. Loop cooperativo principal. O pior caso de uma volta (gravação de EEPROM
     *    ~80 ms + LCD + UART cheia) fica bem abaixo de 500 ms. */
    wdt_enable(WDTO_500MS);
    while (1) {
        wdt_reset();
        process_uart_commands();
        scheduler_dispatch();
    }

    return 0;
}
