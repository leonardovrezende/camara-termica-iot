#ifndef PLANT_SIM_H
#define PLANT_SIM_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float temp_c;
    float ambient_c;
} plant_sim_t;

void  plant_sim_init(plant_sim_t *p, float ambient_c);
float plant_sim_step(plant_sim_t *p,
                     uint8_t heater_pct,
                     uint8_t cooler_pct,
                     uint8_t servo_deg,
                     bool door_open,
                     float dt_sec);

#endif /* PLANT_SIM_H */
