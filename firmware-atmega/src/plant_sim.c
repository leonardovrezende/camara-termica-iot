#include "plant_sim.h"
#include "config.h"

/* Modelo térmico simplificado de 1ª ordem da câmara térmica em MDF:
 *   dT/dt = Q_lamp - Q_cooler - Q_loss
 *
 * A lâmpada halógena fica sempre ligada (na bancada: 30,7 V x 0,23 A ~ 7 W),
 * então o único atuador é o cooler:
 *   - Cooler 0%: estabiliza ~46 C (ambiente 25 C)
 *   - Cooler 100%: estabiliza ~28 C (perto do ambiente)
 *   - Porta aberta: troca térmica com o ambiente 3,5x maior (perturbação visível)
 */
void plant_sim_init(plant_sim_t *p, float ambient_c) {
    p->ambient_c = ambient_c;
    p->temp_c    = ambient_c + 1.0f;
}

float plant_sim_step(plant_sim_t *p,
                     uint8_t cooler_pct,
                     bool door_open,
                     float dt_sec) {
    if (dt_sec <= 0.0f) {
        return p->temp_c;
    }

    float delta_amb = p->temp_c - p->ambient_c;

    /* Taxas em degC/s */
    float fan_eff   = (float)cooler_pct / 100.0f;
    float cool_rate = fan_eff * (0.12f * delta_amb + 0.35f);
    float loss_k    = door_open ? 0.14f : 0.04f;
    float amb_loss  = loss_k * delta_amb;

    float dT = (SIM_LAMP_HEAT_RATE - cool_rate - amb_loss) * dt_sec;
    p->temp_c += dT;

    if (p->temp_c < p->ambient_c) {
        p->temp_c = p->ambient_c;
    } else if (p->temp_c > 85.0f) {
        p->temp_c = 85.0f;
    }

    return p->temp_c;
}
