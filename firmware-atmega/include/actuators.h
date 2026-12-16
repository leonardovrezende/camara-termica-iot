#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <stdint.h>

/* Atuadores da câmara:
 * - Cooler 12 V de 4 fios (Foxconn 92 mm): PWM 25 kHz em Timer1/OC1B (D10) e
 *   tacômetro em PCINT1 (D9).
 * - Servo da tampa (TowerPro MG996R): PWM 50 Hz em Timer2/PB3 (D11), alimentado
 *   em canal exclusivo de 6,0 V (Keithley 1 CH2).
 * A lâmpada halógena (carga térmica) fica sempre ligada em fontes isoladas. */
void     actuators_init(void);
void     actuators_set_cooler_pct(float pct);
uint8_t  actuators_get_cooler_pct(void);
void     actuators_set_servo_us(uint16_t pulse_us, uint8_t opening_pct);
uint8_t  actuators_get_servo_pct(void);
/* Amostra D9 no tick de 1 ms (rejeita ruído 25 kHz do PWM) e devolve pulsos. */
void     actuators_poll_tach_1ms(void);
uint16_t actuators_take_tach_pulses(void);

#endif /* ACTUATORS_H */
