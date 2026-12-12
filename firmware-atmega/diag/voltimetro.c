/* Voltímetro de bancada bare metal (ATmega328P): mede a tensão de um fio desconhecido
 * por um divisor 100k/100k no A3 e diz se ele pode ser ligado a um pino do Uno.
 *
 * Uso (etapa 02, sem multímetro):
 *   make -C firmware-atmega diag-volt flash-diag PORT=/dev/ttyACM1
 *   fio do cooler -> 100k -> nó -> 100k -> GND ; nó -> A3
 *   Saída a cada 0,5 s pela USB do Uno, 38400 bps.
 * Depois, regrave o firmware principal (make SIM=0 flash).
 *
 * Mesmo com 12 V no fio, o A3 vê 6 V através de 100 kΩ (< 0,1 mA no diodo de proteção). */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <stdint.h>
#include <util/delay.h>

#include "uart.h"

#define DIVIDER_RATIO 2U  /* 100k / 100k */

static uint16_t adc_read(uint8_t mux) {
    /* Referência AVcc (REFS0); mux 0..7 = pinos, 14 = bandgap de 1,1 V */
    ADMUX = (uint8_t)((1U << REFS0) | (mux & 0x0FU));
    _delay_ms(2);  /* acomoda a referência / o bandgap */
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 64U; i++) {
        ADCSRA |= (1U << ADSC);
        while (ADCSRA & (1U << ADSC)) {
        }
        sum += ADC;
    }
    return (uint16_t)(sum / 64U);
}

static void put_u(uint32_t v) {
    char tmp[11];
    uint8_t n = 0;
    do { tmp[n++] = (char)('0' + (v % 10U)); v /= 10U; } while (v && n < sizeof(tmp));
    while (n) uart_putc(tmp[--n]);
}

static void put_volts(uint32_t mv) {
    put_u(mv / 1000U);
    uart_putc(',');
    uint32_t c = (mv % 1000U) / 10U;
    uart_putc((char)('0' + c / 10U));
    uart_putc((char)('0' + c % 10U));
    uart_puts(" V");
}

int main(void) {
    uart_init(38400UL);
    ADCSRA = (1U << ADEN) | (1U << ADPS2) | (1U << ADPS1) | (1U << ADPS0);
    DIDR0 |= (1U << ADC3D);
    sei();
    uart_puts("\nVOLTIMETRO A3 (divisor 100k/100k). Ligue o fio ao divisor.\n");

    while (1) {
        /* Vcc real pela leitura do bandgap (1,1 V nominal, +-10%) */
        uint16_t bg = adc_read(14U);
        uint32_t vcc_mv = (bg > 0U) ? (1100UL * 1024UL) / bg : 5000UL;
        uint16_t raw = adc_read(3U);
        uint32_t node_mv = ((uint32_t)raw * vcc_mv) / 1024UL;
        uint32_t wire_mv = node_mv * DIVIDER_RATIO;

        uart_puts("fio = ");
        if (raw >= 1015U) {
            uart_puts(">= ");
        }
        put_volts(wire_mv);
        uart_puts("  (Vcc ");
        put_volts(vcc_mv);
        uart_puts(")  ");
        if (raw >= 1015U || wire_mv > 7000UL) {
            uart_puts("PERIGO: acima de 7 V, NAO ligue ao Uno\n");
        } else if (wire_mv > 5500UL) {
            uart_puts("DUVIDOSO: entre 5,5 e 7 V, nao ligue ainda\n");
        } else {
            uart_puts("OK: seguro para o pino do Uno (<= 5,5 V)\n");
        }
        _delay_ms(400);
    }
}
