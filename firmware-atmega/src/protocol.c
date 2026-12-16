#include "protocol.h"
#include <stdlib.h>
#include <string.h>

static char hex_digit(uint8_t nib) {
    nib &= 0x0FU;
    return (nib < 10U) ? (char)('0' + nib) : (char)('A' + (nib - 10U));
}

static int8_t hex_val(char c) {
    if (c >= '0' && c <= '9') return (int8_t)(c - '0');
    if (c >= 'A' && c <= 'F') return (int8_t)(c - 'A' + 10);
    if (c >= 'a' && c <= 'f') return (int8_t)(c - 'a' + 10);
    return -1;
}

uint8_t proto_checksum(const char *s, uint8_t len) {
    uint8_t cs = 0;
    for (uint8_t i = 0; i < len; i++) {
        cs ^= (uint8_t)s[i];
    }
    return cs;
}

/* Remove \r/\n finais; se houver '*XX', valida o checksum XOR e trunca em '*'.
 * Sem '*', aceita a linha (útil para comandos manuais no terminal). */
bool proto_verify_and_strip(char *line) {
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' ')) {
        line[--len] = '\0';
    }
    if (len == 0) {
        return false;
    }

    char *star = strrchr(line, '*');
    if (star != NULL) {
        if (strlen(star) != 3U) {
            return false;
        }
        int8_t hi = hex_val(star[1]);
        int8_t lo = hex_val(star[2]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        uint8_t expected = (uint8_t)((hi << 4) | lo);
        uint8_t payload_len = (uint8_t)(star - line);
        uint8_t actual = proto_checksum(line, payload_len);
        if (actual != expected) {
            return false;
        }
        *star = '\0';
    }
    return true;
}

static bool parse_float_field(const char *s, float *out) {
    if (s == NULL || *s == '\0') return false;
    char *end = NULL;
    float v = (float)strtod(s, &end);
    if (end == s || (*end != '\0' && *end != ',')) {
        return false;
    }
    *out = v;
    return true;
}

bool proto_parse_command(const char *raw_line, proto_cmd_t *out) {
    char buf[96];
    memset(out, 0, sizeof(*out));
    out->type = PROTO_CMD_INVALID;

    if (raw_line == NULL) return false;
    size_t n = strlen(raw_line);
    if (n == 0 || n >= sizeof(buf)) return false;
    memcpy(buf, raw_line, n + 1U);

    if (!proto_verify_and_strip(buf)) {
        return false;
    }

    if (strcmp(buf, "PING") == 0) {
        out->type = PROTO_CMD_PING;
        return true;
    }
    if (strcmp(buf, "SAVE") == 0) {
        out->type = PROTO_CMD_SAVE;
        return true;
    }
    if (strcmp(buf, "RESET_I") == 0) {
        out->type = PROTO_CMD_RESET_I;
        return true;
    }

    if (strncmp(buf, "SET,", 4) != 0) {
        return false;
    }

    char *key = buf + 4;
    char *comma = strchr(key, ',');
    if (comma == NULL) return false;
    *comma = '\0';
    char *val = comma + 1;

    if (strcmp(key, "KP") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SET_KP;
        return true;
    }
    if (strcmp(key, "KI") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SET_KI;
        return true;
    }
    if (strcmp(key, "KD") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SET_KD;
        return true;
    }
    if (strcmp(key, "SP") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SET_SP;
        return true;
    }
    if (strcmp(key, "SIM") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SET_SIM;
        return true;
    }
    if (strcmp(key, "DOOR") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SET_DOOR;
        return true;
    }
    if (strcmp(key, "SERVO_STEP") == 0) {
        if (!parse_float_field(val, &out->val1)) return false;
        out->type = PROTO_CMD_SERVO_STEP;
        return true;
    }
    if (strcmp(key, "PID") == 0) {
        /* SET,PID,<kp>,<ki>,<kd>,<sp> */
        char *c1 = strchr(val, ',');
        if (!c1) return false;
        *c1 = '\0';
        char *v2 = c1 + 1;
        char *c2 = strchr(v2, ',');
        if (!c2) return false;
        *c2 = '\0';
        char *v3 = c2 + 1;
        char *c3 = strchr(v3, ',');
        if (!c3) return false;
        *c3 = '\0';
        char *v4 = c3 + 1;

        if (!parse_float_field(val, &out->val1)) return false;
        if (!parse_float_field(v2,  &out->val2)) return false;
        if (!parse_float_field(v3,  &out->val3)) return false;
        if (!parse_float_field(v4,  &out->val4)) return false;
        out->type = PROTO_CMD_SET_PID;
        return true;
    }

    return false;
}

/* Helpers sem printf_flt para economizar ~2 KB de flash no ATmega328P */
static uint8_t append_char(char *buf, uint8_t pos, uint8_t max, char c) {
    if (pos + 1U < max) {
        buf[pos++] = c;
    }
    return pos;
}

static uint8_t append_str(char *buf, uint8_t pos, uint8_t max, const char *s) {
    while (*s && pos + 1U < max) {
        buf[pos++] = *s++;
    }
    return pos;
}

static uint8_t append_uint(char *buf, uint8_t pos, uint8_t max, uint32_t v) {
    char tmp[12];
    uint8_t n = 0;
    do {
        tmp[n++] = (char)('0' + (v % 10UL));
        v /= 10UL;
    } while (v > 0UL && n < sizeof(tmp));
    while (n > 0U) {
        pos = append_char(buf, pos, max, tmp[--n]);
    }
    return pos;
}

static uint8_t append_fixed2(char *buf, uint8_t pos, uint8_t max, float val) {
    bool neg = (val < 0.0f);
    if (neg) val = -val;
    if (val > 9999.99f) val = 9999.99f;
    uint32_t scaled = (uint32_t)(val * 100.0f + 0.5f);
    if (neg && scaled > 0UL) {
        pos = append_char(buf, pos, max, '-');
    }
    uint32_t ipart  = scaled / 100UL;
    uint32_t fpart  = scaled % 100UL;
    pos = append_uint(buf, pos, max, ipart);
    pos = append_char(buf, pos, max, '.');
    pos = append_char(buf, pos, max, (char)('0' + (fpart / 10UL)));
    pos = append_char(buf, pos, max, (char)('0' + (fpart % 10UL)));
    return pos;
}

static void finalize_frame(char *buf, uint8_t pos, uint8_t max) {
    uint8_t cs = proto_checksum(buf, pos);
    pos = append_char(buf, pos, max, '*');
    pos = append_char(buf, pos, max, hex_digit(cs >> 4));
    pos = append_char(buf, pos, max, hex_digit(cs));
    pos = append_char(buf, pos, max, '\n');
    buf[pos] = '\0';
}

void proto_format_telemetry(char *buf,
                            uint8_t buf_size,
                            float temp_c,
                            const pid_ctrl_t *pid,
                            uint8_t cooler_pct,
                            bool door_open,
                            bool sim_mode,
                            uint8_t fault,
                            uint8_t warn_flags,
                            uint16_t fan_rpm,
                            uint16_t servo_deg,
                            int8_t servo_pending) {
    /* T,temp,sp,err,P,I,D,cooler,door,kp,ki,kd,sim,fault,warn,rpm,servo_deg,servo_pend*CS\n
     * 18 campos: temp = LM35 (A0), warn = WARN_FAN_STALL, servo_deg = ângulo estimado do
     * servo (0..359, soma dos passos), servo_pend = passos ainda não concluídos (com sinal). */
    uint8_t pos = 0;
    pos = append_str(buf, pos, buf_size, "T,");
    pos = append_fixed2(buf, pos, buf_size, temp_c);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->setpoint);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->last_error);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->term_p);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->term_i);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->term_d);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, cooler_pct);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, door_open ? 1U : 0U);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->kp);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->ki);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_fixed2(buf, pos, buf_size, pid->kd);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, sim_mode ? 1U : 0U);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, fault);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, warn_flags);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, fan_rpm);
    pos = append_char(buf, pos, buf_size, ',');
    pos = append_uint(buf, pos, buf_size, servo_deg);
    pos = append_char(buf, pos, buf_size, ',');
    if (servo_pending < 0) {
        pos = append_char(buf, pos, buf_size, '-');
    }
    pos = append_uint(buf, pos, buf_size,
                      (uint32_t)(servo_pending < 0 ? -(int16_t)servo_pending : servo_pending));
    finalize_frame(buf, pos, buf_size);
}

void proto_format_ack(char *buf, uint8_t buf_size, const char *tag) {
    uint8_t pos = 0;
    pos = append_str(buf, pos, buf_size, "ACK,");
    pos = append_str(buf, pos, buf_size, tag);
    finalize_frame(buf, pos, buf_size);
}

void proto_format_err(char *buf, uint8_t buf_size, const char *reason) {
    uint8_t pos = 0;
    pos = append_str(buf, pos, buf_size, "ERR,");
    pos = append_str(buf, pos, buf_size, reason);
    finalize_frame(buf, pos, buf_size);
}
