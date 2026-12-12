#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "pid.h"
#include "protocol.h"
#include "plant_sim.h"
#include "menu.h"
#include "safety.h"
#include "sensor_fusion.h"
#include "fan_monitor.h"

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

    /* Simula 120 segundos com a lâmpada sempre ligada e malha fechada a 10 Hz */
    for (int i = 0; i < 1200; i++) {
        float out = pid_compute(&pid, plant.temp_c, PID_DT_SEC);
        uint8_t cooler = (uint8_t)(out + 0.5f);
        plant_sim_step(&plant, cooler, false, PID_DT_SEC);
    }

    /* Deve convergir para o setpoint (32.0 C) com erro < 0.5 C */
    assert(nearf(plant.temp_c, 32.0f, 0.5f));
    assert(nearf(pid.last_error, 0.0f, 0.5f));
}

/* A lâmpada fica sempre ligada: sem cooler a câmara esquenta bem acima do
 * ambiente e com cooler a 100% chega perto dele (faixa útil de setpoint). */
static void test_plant_lamp_always_on(void) {
    plant_sim_t plant;
    plant_sim_init(&plant, 25.0f);
    for (int i = 0; i < 6000; i++) plant_sim_step(&plant, 0U, false, PID_DT_SEC);
    float hot = plant.temp_c;
    assert(hot > 40.0f && hot < 60.0f);
    for (int i = 0; i < 6000; i++) plant_sim_step(&plant, 100U, false, PID_DT_SEC);
    assert(plant.temp_c < 30.0f);
    /* Porta aberta aumenta a perda para o ambiente */
    plant_sim_init(&plant, 25.0f);
    for (int i = 0; i < 6000; i++) plant_sim_step(&plant, 0U, true, PID_DT_SEC);
    assert(plant.temp_c < hot);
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
    char tel[128];
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 32.5f, &pid, 45U, false, true, SAFETY_OK,
                           32.4f, 32.6f, 0U, 2400U);
    assert(strncmp(tel, "T,32.50,30.00,2.50,", 19) == 0);
    assert(proto_verify_and_strip(tel));

    /* Regressão: valores negativos muito próximos de zero não devem imprimir "-0.00" */
    pid.last_error = -0.001f;
    pid.term_p     = -0.002f;
    pid.term_d     = -0.004f;
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 30.0f, &pid, 0U, false, true, SAFETY_OK,
                           30.0f, 30.0f, 0U, 0U);
    assert(strstr(tel, "-0.00") == NULL);

    /* Telemetria: T,temp,sp,err,P,I,D,cooler,door,kp,ki,kd,sim,fault,t1,t2,warn,rpm (18 campos) */
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 80.0f, &pid, 100U, false, false,
                           SAFETY_OVERTEMP, 79.10f, 81.25f, FUSION_DIVERGE | WARN_FAN_STALL, 4830U);
    assert(proto_verify_and_strip(tel));
    int fields = 1;
    for (const char *c = tel; *c; c++) {
        if (*c == ',') fields++;
    }
    assert(fields == 18);
    assert(strstr(tel, ",100,0,") != NULL); /* cooler, door */
    /* fault, t1, t2, warn, rpm no fim (o checksum já foi removido) */
    const char *tail = ",2,79.10,81.25,12,4830";
    assert(strcmp(tel + strlen(tel) - strlen(tail), tail) == 0);

    /* Pior caso (valores longos e negativos) cabe no buffer de 128 bytes com checksum */
    pid_init(&pid, 199.99f, 49.99f, 99.99f, 65.0f);
    pid.last_error = -999.99f; pid.term_p = -9999.99f; pid.term_i = -9999.99f; pid.term_d = -9999.99f;
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), FUSION_INVALID_C, &pid, 100U, true, true,
                           SAFETY_SENSOR_FAULT, -99.0f, -99.0f,
                           FUSION_S1_FAIL | FUSION_S2_FAIL | WARN_FAN_STALL, 65535U);
    assert(strlen(tel) < sizeof(tel) - 1U);
    assert(proto_verify_and_strip(tel));

    /* Lâmpada não é controlada pelo sistema: comando de carga térmica não existe mais */
    assert(!proto_parse_command("SET,HEAT,50", &cmd));

    /* SET,SKEW: desvio do LM35 2 no modo SIM (teste do aviso de divergência) */
    assert(proto_parse_command("SET,SKEW,-3.5", &cmd));
    assert(cmd.type == PROTO_CMD_SET_SKEW);
    assert(nearf(cmd.val1, -3.5f, 0.001f));
}

static void test_menu_navigation_and_editing(void) {
    pid_ctrl_t pid;
    menu_state_t m;
    bool sim = false;

    pid_init(&pid, 10.0f, 0.5f, 2.0f, 30.0f);
    menu_init(&m);

    /* Não existe mais tela de carga térmica: depois de Kd vem o modo SIM */
    assert(MENU_SCREEN_EDIT_SIM == MENU_SCREEN_EDIT_KD + 1);

    /* Tela dos dois LM35 logo depois do status */
    assert(MENU_SCREEN_SENSORS == MENU_SCREEN_STATUS + 1);

    /* Gira 3 passos (status -> sensores -> termos PID -> EDIT_SP) */
    menu_handle_input(&m, 3, false, false, &pid, &sim);
    assert(m.screen == MENU_SCREEN_EDIT_SP);
    assert(!m.editing);

    /* Click curto -> entra em edição; gira +3 -> +1.5 C */
    menu_handle_input(&m, 0, true, false, &pid, &sim);
    assert(m.editing);
    menu_handle_input(&m, 3, false, false, &pid, &sim);
    assert(nearf(pid.setpoint, 31.5f, 0.001f));

    /* Long press -> solicita gravação na EEPROM */
    menu_handle_input(&m, 0, false, true, &pid, &sim);
    assert(!m.editing);
    assert(m.save_requested);

    /* Linhas LCD sempre têm exatamente 16 caracteres */
    menu_telemetry_t tel = {32.4f, 45U, false, true, SAFETY_OK, 32.3f, 32.5f, 0U, 2400U};
    char l0[17], l1[17];
    m.screen = MENU_SCREEN_STATUS;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l0) == 16U);
    assert(strlen(l1) == 16U);

    /* Falha de segurança aparece na tela de status sem estourar 16 colunas */
    tel.fault = SAFETY_SENSOR_FAULT;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U);
    assert(strstr(l1, "LM35") != NULL);
    tel.fault = SAFETY_OVERTEMP;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U);
    assert(strstr(l1, "SOBRETEMP") != NULL);

    /* Avisos dos dois LM35 na tela de status (falha geral tem prioridade) */
    tel.fault = SAFETY_OK;
    tel.warn  = FUSION_DIVERGE;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "DIVERG") != NULL);
    tel.warn  = FUSION_S2_FAIL;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "LM35 2") != NULL);

    /* Cooler parado tem prioridade sobre os avisos dos LM35 */
    tel.warn  = FUSION_DIVERGE | WARN_FAN_STALL;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "COOLER PARADO") != NULL);

    /* Tela dos sensores mostra as duas leituras e a diferença */
    m.screen = MENU_SCREEN_SENSORS;
    tel.warn = 0U; tel.t1_c = 26.1f; tel.t2_c = 26.4f;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l0) == 16U && strlen(l1) == 16U);
    assert(strstr(l0, "26.1") != NULL && strstr(l0, "26.4") != NULL);
    assert(strstr(l1, "0.3") != NULL && strstr(l1, "OK") != NULL);
    tel.warn = FUSION_DIVERGE; tel.t2_c = 29.6f;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strstr(l1, "3.5") != NULL && strstr(l1, "DIVERG") != NULL);
    tel.warn = FUSION_S1_FAIL;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "LM35 1") != NULL);
}

/* Regressão ponto 1: LM35 desconectado (~0 C) ou saturado (~110 C) não pode deixar
 * a lâmpada ligada com o cooler parado. */
static void test_safety_sensor_fault(void) {
    safety_state_t s;
    safety_init(&s);

    /* Leituras normais não geram falha */
    for (int i = 0; i < 20; i++) {
        assert(safety_update(&s, 28.0f) == SAFETY_OK);
    }

    /* Sensor aberto: precisa de SAFETY_FAULT_SAMPLES leituras seguidas para disparar */
    for (int i = 0; i < (int)SAFETY_FAULT_SAMPLES - 1; i++) {
        assert(safety_update(&s, 0.4f) == SAFETY_OK);
    }
    assert(safety_update(&s, 0.4f) == SAFETY_SENSOR_FAULT);

    /* Um ruído isolado não reinicia o contador de forma a esconder a falha */
    assert(safety_update(&s, 28.0f) == SAFETY_SENSOR_FAULT);

    /* Recupera só após SAFETY_RECOVER_SAMPLES leituras válidas consecutivas */
    safety_init(&s);
    for (int i = 0; i < (int)SAFETY_FAULT_SAMPLES; i++) safety_update(&s, 109.9f);
    assert(s.fault == SAFETY_SENSOR_FAULT);
    for (int i = 0; i < (int)SAFETY_RECOVER_SAMPLES - 1; i++) {
        assert(safety_update(&s, 30.0f) == SAFETY_SENSOR_FAULT);
    }
    assert(safety_update(&s, 30.0f) == SAFETY_OK);
}

static void test_safety_overtemp_hysteresis(void) {
    safety_state_t s;
    safety_init(&s);

    for (int i = 0; i < (int)SAFETY_FAULT_SAMPLES - 1; i++) {
        assert(safety_update(&s, SAFETY_OVERTEMP_C + 1.0f) == SAFETY_OK);
    }
    assert(safety_update(&s, SAFETY_OVERTEMP_C + 1.0f) == SAFETY_OVERTEMP);

    /* Entre o limiar de retorno e o de disparo continua travado */
    assert(safety_update(&s, SAFETY_OVERTEMP_CLEAR_C + 0.5f) == SAFETY_OVERTEMP);
    /* Abaixo do limiar de retorno libera */
    assert(safety_update(&s, SAFETY_OVERTEMP_CLEAR_C - 0.5f) == SAFETY_OK);
}

static void test_safety_cooler_command(void) {
    /* Normal: repassa a saída do PID limitada a 0..100% */
    assert(nearf(safety_cooler_cmd(SAFETY_OK, 40.0f), 40.0f, 0.001f));
    assert(nearf(safety_cooler_cmd(SAFETY_OK, 140.0f), 100.0f, 0.001f));
    assert(nearf(safety_cooler_cmd(SAFETY_OK, -5.0f), 0.0f, 0.001f));

    /* Qualquer falha: a lâmpada não é controlável, então o cooler vai a 100% */
    assert(nearf(safety_cooler_cmd(SAFETY_SENSOR_FAULT, 0.0f), 100.0f, 0.001f));
    assert(nearf(safety_cooler_cmd(SAFETY_OVERTEMP, 0.0f), 100.0f, 0.001f));
}

/* Etapa 02: dois LM35 lado a lado, temperatura conjunta para o controle. */
static void test_fusion_average_and_single_sensor(void) {
    fusion_state_t f;
    fusion_init(&f);

    /* Os dois válidos: média, sem avisos */
    assert(nearf(fusion_update(&f, 26.0f, 27.0f), 26.5f, 0.001f));
    assert(fusion_flags(&f) == 0U);

    /* LM35 2 aberto (~0 V): sai da média na hora, mesmo antes de ser declarado falho */
    assert(nearf(fusion_update(&f, 26.0f, 0.3f), 26.0f, 0.001f));
    assert(fusion_flags(&f) == 0U);
    for (int i = 1; i < (int)SAFETY_FAULT_SAMPLES; i++) {
        assert(nearf(fusion_update(&f, 26.0f, 0.3f), 26.0f, 0.001f));
    }
    assert(fusion_flags(&f) == FUSION_S2_FAIL);

    /* Volta a ler valores plausíveis, mas só entra na média após SAFETY_RECOVER_SAMPLES */
    for (int i = 0; i < (int)SAFETY_RECOVER_SAMPLES - 1; i++) {
        assert(nearf(fusion_update(&f, 26.0f, 26.4f), 26.0f, 0.001f));
        assert(fusion_flags(&f) == FUSION_S2_FAIL);
    }
    assert(nearf(fusion_update(&f, 26.0f, 26.4f), 26.2f, 0.001f));
    assert(fusion_flags(&f) == 0U);

    /* LM35 1 saturado: usa só o LM35 2 */
    for (int i = 0; i < (int)SAFETY_FAULT_SAMPLES; i++) fusion_update(&f, 109.9f, 30.0f);
    assert(fusion_flags(&f) == FUSION_S1_FAIL);
    assert(nearf(fusion_update(&f, 109.9f, 30.0f), 30.0f, 0.001f));
}

static void test_fusion_divergence_uses_hotter_sensor(void) {
    fusion_state_t f;
    fusion_init(&f);

    /* 3 C de diferença: aviso só depois de FUSION_DIVERGE_SAMPLES leituras seguidas */
    for (int i = 0; i < (int)FUSION_DIVERGE_SAMPLES - 1; i++) {
        assert(nearf(fusion_update(&f, 30.0f, 33.0f), 31.5f, 0.001f));
        assert(fusion_flags(&f) == 0U);
    }
    assert(nearf(fusion_update(&f, 30.0f, 33.0f), 33.0f, 0.001f));
    assert(fusion_flags(&f) == FUSION_DIVERGE);

    /* Histerese: entre o limiar de retorno e o de disparo continua divergente (maior leitura) */
    assert(nearf(fusion_update(&f, 30.0f, 31.8f), 31.8f, 0.001f));
    assert(fusion_flags(&f) == FUSION_DIVERGE);

    /* Abaixo do limiar de retorno volta à média */
    assert(nearf(fusion_update(&f, 30.0f, 31.0f), 30.5f, 0.001f));
    assert(fusion_flags(&f) == 0U);

    /* Ruído isolado acima do limiar não dispara o aviso */
    fusion_update(&f, 30.0f, 33.0f);
    fusion_update(&f, 30.0f, 30.1f);
    for (int i = 0; i < (int)FUSION_DIVERGE_SAMPLES - 1; i++) fusion_update(&f, 30.0f, 33.0f);
    assert(fusion_flags(&f) == 0U);
}

static void test_fusion_both_failed_trips_safety(void) {
    fusion_state_t f;
    safety_state_t s;
    fusion_init(&f);
    safety_init(&s);

    /* Os dois LM35 abertos: valor conjunto inválido leva a falha de sensor e cooler 100% */
    float t = 0.0f;
    for (int i = 0; i < (int)SAFETY_FAULT_SAMPLES; i++) {
        t = fusion_update(&f, 0.2f, 0.1f);
        safety_update(&s, t);
    }
    assert(nearf(t, FUSION_INVALID_C, 0.001f));
    assert(fusion_flags(&f) == (FUSION_S1_FAIL | FUSION_S2_FAIL));
    assert(s.fault == SAFETY_SENSOR_FAULT);
    assert(nearf(safety_cooler_cmd(s.fault, 0.0f), 100.0f, 0.001f));

    /* Com um único sensor válido o sistema segue controlando, sem falha geral */
    fusion_init(&f);
    safety_init(&s);
    for (int i = 0; i < 20; i++) {
        t = fusion_update(&f, 0.2f, 28.0f);
        safety_update(&s, t);
    }
    assert(nearf(t, 28.0f, 0.001f));
    assert(s.fault == SAFETY_OK);
    assert(fusion_flags(&f) == FUSION_S1_FAIL);
}

/* Etapa 02: cooler Delta de 4 fios com tacômetro (2 pulsos por volta). */
static void test_fan_rpm_and_stall(void) {
    /* 80 pulsos em 1 s = 40 voltas/s = 2400 rpm */
    assert(fan_rpm_from_pulses(80U, 1000U) == 2400U);
    assert(fan_rpm_from_pulses(0U, 1000U) == 0U);
    assert(fan_rpm_from_pulses(40U, 500U) == 2400U);

    fan_monitor_t f;
    fan_monitor_init(&f);

    /* Cooler desligado ou em rotação baixa comandada: parado não é defeito */
    for (int i = 0; i < 10; i++) assert(fan_monitor_update(&f, 0U, 0U) == 0U);
    for (int i = 0; i < 10; i++) {
        assert(fan_monitor_update(&f, FAN_STALL_MIN_CMD_PCT - 1U, 0U) == 0U);
    }

    /* Comandado e girando: normal */
    for (int i = 0; i < 10; i++) assert(fan_monitor_update(&f, 100U, 4800U) == 0U);

    /* Comandado e sem pulsos: aviso só após FAN_STALL_SECONDS (tempo de partida) */
    for (int i = 0; i < (int)FAN_STALL_SECONDS - 1; i++) {
        assert(fan_monitor_update(&f, 100U, 0U) == 0U);
    }
    assert(fan_monitor_update(&f, 100U, 0U) == WARN_FAN_STALL);

    /* Comando cai para zero: sem como verificar, o aviso permanece */
    assert(fan_monitor_update(&f, 0U, 0U) == WARN_FAN_STALL);

    /* Voltou a girar: aviso sai na hora */
    assert(fan_monitor_update(&f, 60U, FAN_STALL_RPM + 50U) == 0U);

    /* Rotação abaixo do limiar conta como parado; uma leitura boa zera a contagem */
    fan_monitor_update(&f, 100U, 100U);
    fan_monitor_update(&f, 100U, 3000U);
    for (int i = 0; i < (int)FAN_STALL_SECONDS - 1; i++) {
        assert(fan_monitor_update(&f, 100U, 100U) == 0U);
    }
}

int main(void) {
    test_pid_cooling_direction_and_terms();
    test_pid_anti_windup();
    test_closed_loop_plant_convergence();
    test_protocol_checksum_and_parser();
    test_menu_navigation_and_editing();
    test_safety_sensor_fault();
    test_safety_overtemp_hysteresis();
    test_safety_cooler_command();
    test_plant_lamp_always_on();
    test_fusion_average_and_single_sensor();
    test_fusion_divergence_uses_hotter_sensor();
    test_fusion_both_failed_trips_safety();
    test_fan_rpm_and_stall();
    printf("ALL TESTS PASSED (13/13)\n");
    return 0;
}
