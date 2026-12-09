#ifndef ENCODER_H
#define ENCODER_H

#include <stdbool.h>
#include <stdint.h>

void   inputs_init(void);
void   inputs_poll_10ms(void);
int8_t encoder_take_steps(void);
bool   encoder_take_press(void);
bool   encoder_take_long_press(void);
bool   door_is_open(void);

#endif /* ENCODER_H */
