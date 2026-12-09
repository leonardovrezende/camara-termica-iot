#ifndef EEPROM_CFG_H
#define EEPROM_CFG_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float   kp;
    float   ki;
    float   kd;
    float   setpoint;
    uint8_t heater_pct;
    uint8_t sim_mode;
} persisted_cfg_t;

bool eeprom_cfg_load(persisted_cfg_t *cfg);
void eeprom_cfg_save(const persisted_cfg_t *cfg);

#endif /* EEPROM_CFG_H */
