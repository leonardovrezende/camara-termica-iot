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
    /* O modo de simulação NÃO é persistido: o modo de boot vem só do build (SIM=0/1),
     * para que um SAVE feito em bancada nunca faça a maquete ignorar o LM35. */
} persisted_cfg_t;

bool eeprom_cfg_load(persisted_cfg_t *cfg);
void eeprom_cfg_save(const persisted_cfg_t *cfg);

#endif /* EEPROM_CFG_H */
