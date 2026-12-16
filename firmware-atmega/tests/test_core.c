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
#include "servo_jog.h"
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
                           0U, 2400U, 0U, 0U);
    assert(strncmp(tel, "T,32.50,30.00,2.50,", 19) == 0);
    assert(proto_verify_and_strip(tel));

    /* Regressão: valores negativos muito próximos de zero não devem imprimir "-0.00" */
    pid.last_error = -0.001f;
    pid.term_p     = -0.002f;
    pid.term_d     = -0.004f;
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 30.0f, &pid, 0U, false, true, SAFETY_OK,
                           0U, 0U, 0U, 0);
    assert(strstr(tel, "-0.00") == NULL);

    /* Telemetria: T,temp,sp,err,P,I,D,cooler,door,kp,ki,kd,sim,fault,warn,rpm,servo_deg,servo_pend
     * (18 campos): servo_deg = ângulo estimado (soma dos passos), servo_pend = passos na fila */
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), 80.0f, &pid, 100U, false, false,
                           SAFETY_OVERTEMP, WARN_FAN_STALL, 3850U, 350U, -3);
    assert(proto_verify_and_strip(tel));
    int fields = 1;
    for (const char *c = tel; *c; c++) {
        if (*c == ',') fields++;
    }
    assert(fields == 18);
    assert(strstr(tel, ",100,0,") != NULL); /* cooler, door */
    /* fault, warn, rpm, servo_deg, servo_pend no fim (o checksum já foi removido) */
    const char *tail = ",2,8,3850,350,-3";
    assert(strcmp(tel + strlen(tel) - strlen(tail), tail) == 0);

    /* Pior caso (valores longos e negativos) cabe no buffer de 128 bytes com checksum */
    pid_init(&pid, 199.99f, 49.99f, 99.99f, 65.0f);
    pid.last_error = -999.99f; pid.term_p = -9999.99f; pid.term_i = -9999.99f; pid.term_d = -9999.99f;
    proto_format_telemetry(tel, (uint8_t)sizeof(tel), -99.0f, &pid, 100U, true, true,
                           SAFETY_SENSOR_FAULT, WARN_FAN_STALL, 65535U, 359U, -36);
    assert(strlen(tel) < sizeof(tel) - 1U);
    assert(proto_verify_and_strip(tel));

    /* Passos manuais do servo: SET,SERVO_STEP,<n> (n com sinal = sentido) */
    assert(proto_parse_command("SET,SERVO_STEP,-1", &cmd));
    assert(cmd.type == PROTO_CMD_SERVO_STEP);
    assert(nearf(cmd.val1, -1.0f, 0.001f));
    assert(proto_parse_command("SET,SERVO_STEP,3", &cmd));
    assert(cmd.type == PROTO_CMD_SERVO_STEP && nearf(cmd.val1, 3.0f, 0.001f));
    assert(!proto_parse_command("SET,SERVO_STEP,", &cmd));
    /* Regressão: o alvo em % da tampa (SET,SERVO,<0..100>) saiu */
    assert(!proto_parse_command("SET,SERVO,50", &cmd));

    /* Comandos removidos são rejeitados */
    assert(!proto_parse_command("SET,HEAT,50", &cmd));
    assert(!proto_parse_command("SET,SKEW,-3.5", &cmd));
}

static void test_menu_navigation_and_editing(void) {
    pid_ctrl_t pid;
    menu_state_t m;
    bool sim = false;
    int16_t jog = 0;

    pid_init(&pid, 10.0f, 0.5f, 2.0f, 30.0f);
    menu_init(&m);

    /* Depois de Kd vem o modo SIM; depois de STATUS vem PID_TERMS */
    assert(MENU_SCREEN_EDIT_SIM == MENU_SCREEN_EDIT_KD + 1);
    assert(MENU_SCREEN_PID_TERMS == MENU_SCREEN_STATUS + 1);

    /* Gira 2 passos (status -> termos PID -> EDIT_SP) */
    menu_handle_input(&m, 2, false, false, &pid, &sim, &jog);
    assert(m.screen == MENU_SCREEN_EDIT_SP);
    assert(!m.editing);

    /* Click curto -> entra em edição; gira +3 -> +1.5 C */
    menu_handle_input(&m, 0, true, false, &pid, &sim, &jog);
    assert(m.editing);
    menu_handle_input(&m, 3, false, false, &pid, &sim, &jog);
    assert(nearf(pid.setpoint, 31.5f, 0.001f));

    /* Toque longo sempre muda de tela (sai da edição sem desfazer o valor).
     * Regressão: ele salvava na EEPROM; agora a gravação é só pelo comando SAVE. */
    menu_handle_input(&m, 0, false, true, &pid, &sim, &jog);
    assert(!m.editing);
    assert(m.screen == MENU_SCREEN_EDIT_KP);
    assert(nearf(pid.setpoint, 31.5f, 0.001f));
    assert(jog == 0);  /* editar o setpoint não gira o servo */

    /* Em tela que não edita também avança, e na última volta ao STATUS */
    m.screen = MENU_SCREEN_STATUS;
    menu_handle_input(&m, 0, false, true, &pid, &sim, &jog);
    assert(m.screen == MENU_SCREEN_PID_TERMS && !m.editing);
    m.screen = MENU_SCREEN_EDIT_SERVO;
    m.editing = true;
    menu_handle_input(&m, 0, false, true, &pid, &sim, &jog);
    assert(m.screen == MENU_SCREEN_STATUS && !m.editing && jog == 0);

    /* Linhas LCD sempre têm exatamente 16 caracteres */
    menu_telemetry_t tel = {32.4f, 45U, 0U, 0, false, true, SAFETY_OK, 0U, 2400U};
    char l0[17], l1[17];
    m.screen = MENU_SCREEN_STATUS;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l0) == 16U);
    assert(strlen(l1) == 16U);

    /* Falha de segurança e cooler parado aparecem na tela de status sem estourar 16 colunas */
    tel.fault = SAFETY_SENSOR_FAULT;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "LM35") != NULL);
    tel.fault = SAFETY_OVERTEMP;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "SOBRETEMP") != NULL);
    tel.fault = SAFETY_OK;
    tel.warn  = WARN_FAN_STALL;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "COOLER PARADO") != NULL);
    tel.warn = 0U;
}

/* Servo pelo encoder: tela própria, a um passo anti-horário do STATUS. Em edição, cada
 * passo do encoder vira um passo do servo no mesmo sentido. */
static void test_menu_servo_jog(void) {
    pid_ctrl_t pid;
    menu_state_t m;
    bool sim = false;
    int16_t jog = 0;
    char l0[17], l1[17];

    pid_init(&pid, 10.0f, 0.5f, 2.0f, 30.0f);
    menu_init(&m);
    assert(MENU_SCREEN_EDIT_SERVO == MENU_SCREEN_COUNT - 1);

    /* Um passo anti-horário a partir do STATUS chega na tela do servo; navegar não gira */
    menu_handle_input(&m, -1, false, false, &pid, &sim, &jog);
    assert(m.screen == MENU_SCREEN_EDIT_SERVO);
    assert(jog == 0);

    /* Clique entra em edição; cada passo do encoder pede um passo do servo, com o sentido */
    menu_handle_input(&m, 0, true, false, &pid, &sim, &jog);
    assert(m.editing && jog == 0);
    menu_handle_input(&m, 3, false, false, &pid, &sim, &jog);
    assert(jog == 3);
    jog = 0;
    menu_handle_input(&m, -2, false, false, &pid, &sim, &jog);
    assert(jog == -2);
    jog = 0;

    /* Novo clique sai da edição: girar volta a navegar e não move o servo */
    menu_handle_input(&m, 0, true, false, &pid, &sim, &jog);
    assert(!m.editing);
    menu_handle_input(&m, 1, false, false, &pid, &sim, &jog);
    assert(jog == 0 && m.screen == MENU_SCREEN_STATUS);

    /* LCD: ângulo estimado (soma dos passos) e passos na fila, sempre 16 colunas */
    m.screen = MENU_SCREEN_EDIT_SERVO;
    m.editing = true;
    menu_telemetry_t tel = {32.4f, 45U, 120U, 0, true, false, SAFETY_OK, 0U, 2400U};
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l0) == 16U && strlen(l1) == 16U);
    assert(strstr(l0, "10") != NULL);   /* tamanho do passo */
    assert(strstr(l1, "120\xDF") != NULL);
    tel.servo_deg = 359U; tel.servo_pending = -36;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l1) == 16U && strstr(l1, "359") != NULL && strstr(l1, "-36") != NULL);
    m.editing = false;
    menu_format_lines(&m, &pid, &tel, l0, l1);
    assert(strlen(l0) == 16U && strstr(l0, "SERVO") != NULL);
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

/* Cooler de 4 fios com tacômetro (2 pulsos por volta). */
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

/* Roda a tarefa do servo (20 ms) até ficar ocioso e conta os quadros de cada pulso */
typedef struct { uint16_t pos, neg, stop_between; } jog_count_t;
static jog_count_t jog_run_until_idle(servo_jog_t *j) {
    jog_count_t c = {0U, 0U, 0U};
    bool moved = false;
    uint16_t stops = 0U;
    for (int i = 0; i < 2000; i++) {
        uint16_t p = servo_jog_update(j, SERVO_PERIOD_MS);
        if (p == SERVO_POS_US || p == SERVO_NEG_US) {
            if (moved) c.stop_between = (uint16_t)(c.stop_between + stops);
            stops = 0U;
            moved = true;
            if (p == SERVO_POS_US) c.pos++; else c.neg++;
        } else {
            assert(p == SERVO_STOP_US);
            stops++;
            if (servo_jog_pending(j) == 0 && j->gap_ms == 0U) break;
        }
    }
    assert(servo_jog_pending(j) == 0);
    return c;
}

/* Servo contínuo em passos manuais: sem realimentação, cada passo é um giro de duração fixa
 * no sentido pedido; o ângulo é só a soma dos passos.
 * Regressão: o alvo em % com fechamento até o fim de curso saiu. */
static void test_servo_jog_steps(void) {
    const uint16_t frames = SERVO_STEP_MS / SERVO_PERIOD_MS;
    assert(SERVO_STEP_MS % SERVO_PERIOD_MS == 0U && frames >= 1U);
    assert(SERVO_POS_US != SERVO_STOP_US && SERVO_NEG_US != SERVO_STOP_US);

    servo_jog_t j;
    servo_jog_init(&j);
    assert(j.pulse_us == SERVO_STOP_US && j.angle_deg == 0U && servo_jog_pending(&j) == 0);
    for (int i = 0; i < 100; i++) {
        assert(servo_jog_update(&j, SERVO_PERIOD_MS) == SERVO_STOP_US);  /* parado sem pedido */
    }

    /* +1 passo: exatamente SERVO_STEP_MS girando no sentido positivo e depois para */
    servo_jog_add(&j, 1);
    assert(servo_jog_pending(&j) == 1);
    jog_count_t c = jog_run_until_idle(&j);
    assert(c.pos == frames && c.neg == 0U);
    assert(j.angle_deg == SERVO_STEP_DEG);

    /* -1 passo volta; outro -1 passa por zero e dá a volta no círculo */
    servo_jog_add(&j, -1);
    c = jog_run_until_idle(&j);
    assert(c.neg == frames && c.pos == 0U && j.angle_deg == 0U);
    servo_jog_add(&j, -1);
    jog_run_until_idle(&j);
    assert(j.angle_deg == 360U - SERVO_STEP_DEG);

    /* Passos seguidos: cada um parte do repouso, com a pausa entre eles */
    servo_jog_init(&j);
    servo_jog_add(&j, 2);
    servo_jog_update(&j, SERVO_PERIOD_MS);
    assert(servo_jog_pending(&j) == 2);  /* 1 girando + 1 na fila */
    c = jog_run_until_idle(&j);
    assert(c.pos == 2U * frames - 1U);   /* o primeiro quadro já foi consumido acima */
    assert(c.stop_between * SERVO_PERIOD_MS == SERVO_STEP_GAP_MS);
    assert(j.angle_deg == 2U * SERVO_STEP_DEG);

    /* Setas opostas antes de girar se cancelam */
    servo_jog_init(&j);
    servo_jog_add(&j, 3);
    servo_jog_add(&j, -3);
    c = jog_run_until_idle(&j);
    assert(c.pos == 0U && c.neg == 0U && j.angle_deg == 0U);

    /* Seta oposta durante um passo: ele termina e o passo contrário vem depois (saldo 0) */
    servo_jog_add(&j, 1);
    assert(servo_jog_update(&j, SERVO_PERIOD_MS) == SERVO_POS_US);
    servo_jog_add(&j, -1);
    c = jog_run_until_idle(&j);
    assert(c.neg == frames && j.angle_deg == 0U);

    /* Fila limitada a uma volta em cada sentido */
    servo_jog_add(&j, 1000);
    assert(servo_jog_pending(&j) == SERVO_JOG_MAX_PENDING);
    servo_jog_add(&j, -2000);
    assert(servo_jog_pending(&j) == -SERVO_JOG_MAX_PENDING);

    /* Uma volta completa de passos volta ao ângulo inicial */
    servo_jog_init(&j);
    servo_jog_add(&j, (int16_t)(360U / SERVO_STEP_DEG));
    c = jog_run_until_idle(&j);
    assert(c.pos == (360U / SERVO_STEP_DEG) * frames && j.angle_deg == 0U);
}

/* Regressão: ruído de 25 kHz acoplado no fio do tacômetro (D9) durante PWM
 * intermediário (1..99%) não pode inflar o RPM; pulsos reais do Delta 80 mm
 * (~3,5 ms LOW a 4.300 rpm) devem ser contados integralmente. */
static void test_tach_crosstalk_filter(void) {
    tach_filter_t tf;
    tach_filter_init(&tf);

    /* 1. Cooler parado recebendo glitches de 25 kHz (LOW por < 40 us e volta a HIGH)
     *    mesmo quando o tick de 1 ms cai exatamente durante o glitch: deve dar 0 pulsos */
    uint16_t false_pulses = 0U;
    for (int ms = 0; ms < 1000; ms++) {
        if (tach_filter_edge(&tf, true))  false_pulses++;
        if (tach_filter_tick_1ms(&tf, true)) false_pulses++;
        if (tach_filter_edge(&tf, false)) false_pulses++;
    }
    assert(false_pulses == 0U);

    /* 2. Cooler real girando a ~4.285 rpm (período 7 ms: 3 ms LOW + 4 ms HIGH com
     *    glitches de 25 kHz na metade HIGH) ao longo de 1 s (~142 pulsos) */
    tach_filter_init(&tf);
    uint16_t real_pulses = 0U;
    for (int ms = 0; ms < 1000; ms++) {
        int phase = ms % 7;
        if (phase == 0) {
            if (tach_filter_edge(&tf, true)) real_pulses++;
        } else if (phase == 3) {
            if (tach_filter_edge(&tf, false)) real_pulses++;
        }
        bool pin_low = (phase < 3);
        if (pin_low) {
            if (tach_filter_tick_1ms(&tf, true)) real_pulses++;
        } else {
            /* Glitches de 25 kHz na metade HIGH */
            if (tach_filter_edge(&tf, true))  real_pulses++;
            if (tach_filter_tick_1ms(&tf, true)) real_pulses++;
            if (tach_filter_edge(&tf, false)) real_pulses++;
        }
    }
    uint16_t rpm = fan_rpm_from_pulses(real_pulses, 1000U);
    assert(rpm >= 4100U && rpm <= 4450U);

    /* 3. Pino travado em LOW (ímã parado sobre o sensor Hall): conta no máximo 1 vez */
    tach_filter_init(&tf);
    uint16_t stuck_pulses = 0U;
    if (tach_filter_edge(&tf, true)) stuck_pulses++;
    for (int ms = 0; ms < 500; ms++) {
        if (tach_filter_tick_1ms(&tf, true)) stuck_pulses++;
    }
    assert(stuck_pulses <= 1U);
}

/* Controle automático do servo acoplado ao PID com curso calibrado (+3 passos) e
 * parada pelo fim de curso real (door=0) ao fechar. */
static void test_servo_auto_control(void) {
    servo_jog_t j;
    servo_jog_init(&j);

    /* Abaixo de 70%: permanece fechado e parado */
    assert(!servo_jog_auto_update(&j, false, 40.0f, false));
    assert(j.auto_state == SERVO_AUTO_CLOSED && servo_jog_pending(&j) == 0);

    /* Cooler >= 70%: abre exatamente SERVO_OPEN_STEPS (+3) e nunca acumula mais passos */
    assert(servo_jog_auto_update(&j, false, 80.0f, false));
    assert(j.auto_state == SERVO_AUTO_OPEN && servo_jog_pending(&j) == SERVO_OPEN_STEPS);
    jog_run_until_idle(&j);
    assert(j.angle_deg == SERVO_OPEN_STEPS * SERVO_STEP_DEG);

    /* Permanecer em 100% ou na zona de histerese (55..70%) não move o servo novamente */
    for (int i = 0; i < 20; i++) {
        assert(!servo_jog_auto_update(&j, false, 100.0f, true));
        assert(!servo_jog_auto_update(&j, false, 62.0f, true));
    }
    assert(servo_jog_pending(&j) == 0 && j.auto_state == SERVO_AUTO_OPEN);

    /* Cooler <= 55%: fecha 1 passo por vez e para assim que door_open virar false (re-zera 0 deg) */
    assert(servo_jog_auto_update(&j, false, 40.0f, true));
    assert(j.auto_state == SERVO_AUTO_CLOSING && servo_jog_pending(&j) == -1);
    jog_run_until_idle(&j);
    assert(servo_jog_auto_update(&j, false, 40.0f, true));
    assert(servo_jog_pending(&j) == -1);
    jog_run_until_idle(&j);
    /* Fim de curso fechou (door_open = false): para imediatamente e re-zera ângulo */
    assert(servo_jog_auto_update(&j, false, 40.0f, false));
    assert(j.auto_state == SERVO_AUTO_CLOSED && servo_jog_pending(&j) == 0 && j.angle_deg == 0U);

    /* Falha térmica abre +3 passos; ao voltar ao normal sem fim de curso (door sempre true),
     * trava em SERVO_CLOSE_MAX_STEPS (5) para nunca girar sem parar */
    assert(servo_jog_auto_update(&j, true, 0.0f, false));
    assert(j.auto_state == SERVO_AUTO_OPEN && servo_jog_pending(&j) == SERVO_OPEN_STEPS);
    jog_run_until_idle(&j);

    int close_steps = 0;
    for (int i = 0; i < 20; i++) {
        servo_jog_auto_update(&j, false, 0.0f, true);
        if (servo_jog_pending(&j) < 0) {
            close_steps += -servo_jog_pending(&j);
            jog_run_until_idle(&j);
        }
    }
    assert(close_steps == SERVO_CLOSE_MAX_STEPS);
    assert(j.auto_state == SERVO_AUTO_CLOSED && servo_jog_pending(&j) == 0);

    /* Reabrir no meio do fechamento compensa só os passos já descidos (nunca passa do teto +3) */
    servo_jog_init(&j);
    servo_jog_auto_update(&j, false, 90.0f, false);
    jog_run_until_idle(&j);
    /* Desce 1 passo */
    servo_jog_auto_update(&j, false, 20.0f, true);
    jog_run_until_idle(&j);
    /* Temperatura sobe de novo antes de fechar: deve repor apenas +1 passo */
    assert(servo_jog_auto_update(&j, false, 85.0f, true));
    assert(j.auto_state == SERVO_AUTO_OPEN && servo_jog_pending(&j) == 1);
    jog_run_until_idle(&j);
    assert(j.angle_deg == SERVO_OPEN_STEPS * SERVO_STEP_DEG);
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
    test_fan_rpm_and_stall();
    test_menu_servo_jog();
    test_servo_jog_steps();
    test_tach_crosstalk_filter();
    test_servo_auto_control();
    printf("ALL TESTS PASSED (14/14)\n");
    return 0;
}
