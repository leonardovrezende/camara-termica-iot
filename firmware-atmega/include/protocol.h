#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>
#include "pid.h"

typedef enum {
    PROTO_CMD_NONE = 0,
    PROTO_CMD_SET_KP,
    PROTO_CMD_SET_KI,
    PROTO_CMD_SET_KD,
    PROTO_CMD_SET_SP,
    PROTO_CMD_SET_PID,
    PROTO_CMD_SET_SIM,
    PROTO_CMD_SET_DOOR,
    PROTO_CMD_SERVO_STEP,  /* SET,SERVO_STEP,<n>: n passos manuais do servo (sinal = sentido) */
    PROTO_CMD_RESET_I,
    PROTO_CMD_SAVE,
    PROTO_CMD_PING,
    PROTO_CMD_INVALID
} proto_cmd_type_t;

typedef struct {
    proto_cmd_type_t type;
    float            val1;
    float            val2;
    float            val3;
    float            val4;
} proto_cmd_t;

uint8_t proto_checksum(const char *s, uint8_t len);
bool    proto_verify_and_strip(char *line);
bool    proto_parse_command(const char *raw_line, proto_cmd_t *out);
void    proto_format_telemetry(char *buf,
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
                               int8_t servo_pending);
void    proto_format_ack(char *buf, uint8_t buf_size, const char *tag);
void    proto_format_err(char *buf, uint8_t buf_size, const char *reason);

#endif /* PROTOCOL_H */
