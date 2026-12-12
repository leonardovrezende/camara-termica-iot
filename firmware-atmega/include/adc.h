#ifndef ADC_H
#define ADC_H

#include <stdint.h>

void     adc_init(void);
uint16_t adc_read_avg(uint8_t channel, uint8_t samples);
float    adc_read_lm35_c(uint8_t channel);

#endif /* ADC_H */
