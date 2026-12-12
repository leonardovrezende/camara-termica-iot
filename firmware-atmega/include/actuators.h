#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <stdint.h>

/* Único atuador do sistema: cooler 12 V (exaustor) em OC2A / D11.
 * A lâmpada halógena (carga térmica) fica sempre ligada, fora do controle do ATmega. */
void    actuators_init(void);
void    actuators_set_cooler_pct(float pct);
uint8_t actuators_get_cooler_pct(void);

#endif /* ACTUATORS_H */
