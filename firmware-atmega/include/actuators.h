#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <stdint.h>

/* Atuadores da câmara:
 * - Cooler 12 V de 4 fios (Delta 80 mm ou Foxconn 92 mm): PWM 25 kHz em Timer1/OC1B (D10)
 *   e tacômetro em PCINT1 (D9).
 * - Servo da tampa (TowerPro MG996R 360 deg): PWM 50 Hz em Timer2/PB3 (D11), alimentado
 *   em canal exclusivo de 6,0 V (Keithley 1 CH2).
 * A lâmpada halógena (carga térmica) fica sempre ligada em fontes isoladas. */
void     actuators_init(void);
void     actuators_set_cooler_pct(float pct);
uint8_t  actuators_get_cooler_pct(void);
void     actuators_set_servo_us(uint16_t pulse_us);
/* Chamado no tick de 1 ms: desconta o holdoff de 2 ms que o PCINT1 (D9) arma a cada pulso
 * contado, rejeitando o ruído de 25 kHz do PWM acoplado no fio do tacômetro. */
void     actuators_poll_tach_1ms(void);
uint16_t actuators_take_tach_pulses(void);

#endif /* ACTUATORS_H */
