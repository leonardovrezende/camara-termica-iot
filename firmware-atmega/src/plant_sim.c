#include "plant_sim.h"
#include "config.h"

/* Modelo térmico simplificado de 1ª ordem da câmara térmica em MDF:
 *   dT/dt = (P_heat - P_cool - P_loss) / C_th
 *
 * Calibrado para parecer fisicamente com o resistor 22R/25W (6.5 W em 12V)
 * e um cooler 12V + damper SG90 numa caixa pequena de MDF:
 *   - Com heater = 60% e cooler = 0%, estabiliza ~46 C (ambiente 25 C)
 *   - Com cooler = 100% e damper aberto, resfria rápido de volta perto do ambiente
 *   - Com porta aberta, troca térmica com o ambiente dobra (perturbação visível)
 */
void plant_sim_init(plant_sim_t *p, float ambient_c) {
    p->ambient_c = ambient_c;
    p->temp_c    = ambient_c + 1.0f;
}

float plant_sim_step(plant_sim_t *p,
                     uint8_t heater_pct,
                     uint8_t cooler_pct,
                     uint8_t servo_deg,
                     bool door_open,
                     float dt_sec) {
    if (dt_sec <= 0.0f) {
        return p->temp_c;
    }

    /* Fator efetivo de abertura do damper (0.25 mínimo mesmo fechado, até 1.0 aberto) */
    float damper_norm = 0.25f;
    if (servo_deg > SERVO_CLOSED_DEG) {
        float span = (float)(SERVO_OPEN_DEG - SERVO_CLOSED_DEG);
        float rel  = (float)(servo_deg - SERVO_CLOSED_DEG) / span;
        if (rel > 1.0f) rel = 1.0f;
        damper_norm = 0.25f + 0.75f * rel;
    }

    float delta_amb = p->temp_c - p->ambient_c;

    /* Taxas em degC/s */
    float heat_rate = ((float)heater_pct / 100.0f) * 1.40f; /* aquecimento do resistor */
    float fan_eff   = ((float)cooler_pct / 100.0f) * damper_norm;
    float cool_rate = fan_eff * (0.12f * delta_amb + 0.35f);
    float loss_k    = door_open ? 0.14f : 0.04f;
    float amb_loss  = loss_k * delta_amb;

    float dT = (heat_rate - cool_rate - amb_loss) * dt_sec;
    p->temp_c += dT;

    if (p->temp_c < p->ambient_c) {
        p->temp_c = p->ambient_c;
    } else if (p->temp_c > 85.0f) {
        p->temp_c = 85.0f;
    }

    return p->temp_c;
}
