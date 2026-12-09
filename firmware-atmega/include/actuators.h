#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <stdint.h>

void    actuators_init(void);
void    actuators_set_cooler_pct(float pct);
void    actuators_set_servo_deg(uint8_t deg);
void    actuators_set_heater_pct(uint8_t pct);
uint8_t actuators_get_cooler_pct(void);
uint8_t actuators_get_servo_deg(void);
uint8_t actuators_get_heater_pct(void);

#endif /* ACTUATORS_H */
