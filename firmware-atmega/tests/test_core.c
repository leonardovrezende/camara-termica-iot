#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "pid.h"
#include "protocol.h"
#include "plant_sim.h"
#include "menu.h"

static bool nearf(float a, float b, float tol) {
    return fabsf(a - b) <= tol;
}

static void test_pid_cooling_direction_and_terms(void) {
    pid_ctrl_t pid;
    pid_init(&pid, 10.0f, 1.0f, 2.0f, 30.0f);

    /* T = 35 C > SP = 30 C => erro = +5 C => P = 50, I = 0.5 (dt=0.1), D = 0 no 1o passo */
    float out1 = pid_compute(&pid, 35.0f, 0.1f);
    assert(nearf(pid.last_error, 5.0f, 0.001f));
    assert(nearf(pid.term_p, 50.0f, 0.001f));
    assert(nearf(pid.term_i, 0.5f, 0.01f));
    assert(nearf(pid.term_d, 0.0f, 0.001f));
    assert(nearf(out1, 50.5f, 0.01f));

    /* T cai para 34 C => erro = +4 C => de/dt = -10 C/s => D negativo freia resposta */
    float out2 = pid_compute(&pid, 34.0f, 0.1f);
    assert(pid.term_d < 0.0f);
    assert(out2 < out1);

    /* T = 25 C < SP = 30 C => erro = -5 C => saída satura em 0% */
    float out3 = pid_compute(&pid, 25.0f, 0.1f);
    assert(nearf(out3, 0.0f, 0.001f));
}

static void test_pid_anti_windup(void) {
    pid_ctrl_t pid;
    pid_init(&pid, 20.0f, 5.0f, 0.0f, 25.0f);

    /* Erro grande (+15 C) satura em 100% por 100 passos: integral não deve explodir */
    for (int i = 0; i < 100; i++) {
        float out = pid_compute(&pid, 40.0f, 0.1f);
        assert(nearf(out, 100.0f, 0.001f));
    }
    float integral_at_sat = pid.integral;
    assert(integral_at_sat < 2.0f); /* clamping impediu windup */
}

static void test_closed_loop_plant_convergence(void) {
    pid_ctrl_t pid;
    plant_sim_t plant;
    pid_init(&pid, DEFAULT_KP, DEFAULT_KI, DEFAULT_KD, 32.0f);
    plant_sim_init(&plant, 25.0f);

    /* Simula 120 segundos com carga térmica 60% e malha fechada a 10 Hz */
    for (int i = 0; i < 1200; i++) {
        float out = pid_compute(&pid, plant.temp_c, PID_DT_SEC);
        uint8_t cooler = (uint8_t)(out + 0.5f);
        uint8_t servo  = (uint8_t)(SERVO_CLOSED_DEG + ((SERVO_OPEN_DEG - SERVO_CLOSED_DEG) * out) / 100.0f);
        plant_sim_step(&plant, 60U, cooler, servo, false, PID_DT_SEC);
    }

    /* Deve convergir para o setpoint (32.0 C) com erro < 0.5 C */
    assert(nearf(plant.temp_c, 32.0f, 0.5f));
    assert(nearf(pid.last_error, 0.0f, 0.5f));
}

static void test_protocol_checksum_and_parser(void) {
    proto_cmd_t cmd;

    /* Sem checksum (terminal manual) */
    assert(proto_parse_command("SET,KP,15.5\n", &cmd));
    assert(cmd.type == PROTO_CMD_SET_KP);
    assert(nearf(cmd.val1, 15.5f, 0.001f));

    /* SET,PID completo com checksum válido */
    const char *payload = "SET,PID,12.50,0.75,3.25,31.00";
    uint8_t cs = proto_checksum(payload, (uint8_t)strlen(payload));
    char frame[80];
    snprintf(frame, sizeof(frame), "%s*%02X\n", payload, cs);
    assert(proto_parse_command(frame, &cmd));
    assert(cmd.type == PROTO_CMD_SET_PID);
    assert(nearf(cmd.val1, 12.50f, 0.001f));
    assert(nearf(cmd.val2, 0.75f, 0.001f));
    assert(nearf(cmd.val3, 3.25f, 0.001f));
    assert(nearf(cmd.val4, 31.00f, 0.001f));

    /* Checksum corrompido deve ser rejeitado */
    snprintf(frame, sizeof(frame), "%s*%02X\n", payload, (uint8_t)(cs ^ 0xFFU));
    assert(!proto_parse_command(frame, &cmd));

    /* Formatação de telemetria deve gerar frame com checksum válido */
    pid_ctrl_t pid;
    pid_init(&pid, 12.0f, 0.8f, 4.0f, 30.0f);
    pid_compute(&pid, 32.5f, 0.1f);
    char tel[112];
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 32.5f, &pid, 45U, 82U, 60U, false, true);
    assert(strncmp(tel, "T,32.50,30.00,2.50,", 19) == 0);
    assert(proto_verify_and_strip(tel));

    /* Regressão: valores negativos muito próximos de zero não devem imprimir "-0.00" */
    pid.last_error = -0.001f;
    pid.term_p     = -0.002f;
    pid.term_d     = -0.004f;
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 30.0f, &pid, 0U, 15U, 60U, false, true);
    assert(strstr(tel, "-0.00") == NULL);
}

static void test_menu_navigation_and_editing(void) {
    pid_ctrl_t pid;
    menu_state_t m;
    uint8_t heater = 60U;
    bool sim = false;

    pid_init(&pid, 10.0f, 0.5f, 2.0f, 30.0f);
    menu_init(&m);

    /* Gira 2 passos -> vai para EDIT_SP */
    menu_handle_input(&m, 2, false, false, &pid, &heater, &sim);
    assert(m.screen == MENU_SCREEN_EDIT_SP);
    assert(!m.editing);

    /* Click curto -> entra em edição; gira +3 -> +1.5 C */
    menu_handle_input(&m, 0, true, false, &pid, &heater, &sim);
    assert(m.editing);
    menu_handle_input(&m, 3, false, false, &pid, &heater, &sim);
    assert(nearf(pid.setpoint, 31.5f, 0.001f));

    /* Long press -> solicita gravação na EEPROM */
    menu_handle_input(&m, 0, false, true, &pid, &heater, &sim);
    assert(!m.editing);
    assert(m.save_requested);

    /* Linhas LCD sempre têm exatamente 16 caracteres */
    menu_telemetry_t tel = {32.4f, 45U, 80U, 60U, false, true};
    char l0[17], l1[17];
    m.screen = MENU_SCREEN_STATUS;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l0) == 16U);
    assert(strlen(l1) == 16U);
}

int main(void) {
    test_pid_cooling_direction_and_terms();
    test_pid_anti_windup();
    test_closed_loop_plant_convergence();
    test_protocol_checksum_and_parser();
    test_menu_navigation_and_editing();
    printf("ALL TESTS PASSED (5/5)\n");
    return 0;
}
