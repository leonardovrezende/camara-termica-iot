#include "adc.h"
#include "config.h"
#include <avr/io.h>

void adc_init(void) {
    /* Referência interna de 1.1 V (REFS1=1, REFS0=1) -> ideal para LM35 (10 mV/C) */
    ADMUX  = (1U << REFS1) | (1U << REFS0);
    /* Habilita ADC, prescaler 128 -> 16 MHz / 128 = 125 kHz */
    ADCSRA = (1U << ADEN) | (1U << ADPS2) | (1U << ADPS1) | (1U << ADPS0);
    /* Desabilita buffer digital no PC0 (ADC0) para reduzir ruído */
    DIDR0 |= (1U << ADC0D);

    /* Descarta primeira conversão após estabilização da referência interna */
    (void)adc_read_avg(0U, 2U);
}

static uint16_t adc_read_single(uint8_t channel) {
    ADMUX = (uint8_t)((ADMUX & 0xF0U) | (channel & 0x07U));
    ADCSRA |= (1U << ADSC);
    while (ADCSRA & (1U << ADSC)) {
        /* aguarda fim da conversão (~104 us) */
    }
    return ADC;
}

uint16_t adc_read_avg(uint8_t channel, uint8_t samples) {
    if (samples == 0U) samples = 1U;
    uint32_t sum = 0;
    for (uint8_t i = 0; i < samples; i++) {
        sum += adc_read_single(channel);
    }
    return (uint16_t)(sum / samples);
}

float adc_read_lm35_c(void) {
    /* Oversampling 16x reduz ruído de chaveamento do PWM */
    uint16_t raw = adc_read_avg(0U, 16U);
    float mv = ((float)raw * ADC_VREF_MV) / 1024.0f;
    return mv / 10.0f; /* LM35: 10 mV / degC */
}
