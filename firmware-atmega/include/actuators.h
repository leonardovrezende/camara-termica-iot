#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <stdint.h>

/* Único atuador do sistema: cooler 12 V de 4 fios (Delta QUR0812SH), PWM de 25 kHz
 * em OC1B / D10 e tacômetro em PCINT1 / D9.
 * A lâmpada halógena (carga térmica) fica sempre ligada, fora do controle do ATmega. */
void    actuators_init(void);
void    actuators_set_cooler_pct(float pct);
uint8_t actuators_get_cooler_pct(void);
/* Bordas de descida do tacômetro desde a última chamada (2 por volta). */
uint16_t actuators_take_tach_pulses(void);

#endif /* ACTUATORS_H */
