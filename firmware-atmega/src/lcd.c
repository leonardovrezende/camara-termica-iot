#include "lcd.h"
#include "config.h"
#include <avr/io.h>
#include <util/delay.h>
#include <string.h>

/* Pinagem HD44780 4-bit:
 *   RS = PB4 (D12), E = PB5 (D13)
 *   D4 = PD5 (D5),  D5 = PD6 (D6), D6 = PD7 (D7), D7 = PB0 (D8) */
#define LCD_RS_BIT PB4
#define LCD_E_BIT  PB5
#define LCD_D4_BIT PD5
#define LCD_D5_BIT PD6
#define LCD_D6_BIT PD7
#define LCD_D7_BIT PB0

static char g_cache[2][17];

static void lcd_pulse_enable(void) {
    PORTB |= (1U << LCD_E_BIT);
    _delay_us(1);
    PORTB &= (uint8_t)~(1U << LCD_E_BIT);
    _delay_us(45);
}

static void lcd_write_nibble(uint8_t nib) {
    if (nib & 0x01U) PORTD |=  (1U << LCD_D4_BIT);
    else             PORTD &= (uint8_t)~(1U << LCD_D4_BIT);

    if (nib & 0x02U) PORTD |=  (1U << LCD_D5_BIT);
    else             PORTD &= (uint8_t)~(1U << LCD_D5_BIT);

    if (nib & 0x04U) PORTD |=  (1U << LCD_D6_BIT);
    else             PORTD &= (uint8_t)~(1U << LCD_D6_BIT);

    if (nib & 0x08U) PORTB |=  (1U << LCD_D7_BIT);
    else             PORTB &= (uint8_t)~(1U << LCD_D7_BIT);

    lcd_pulse_enable();
}

static void lcd_send_byte(uint8_t value, uint8_t is_data) {
    if (is_data) PORTB |=  (1U << LCD_RS_BIT);
    else         PORTB &= (uint8_t)~(1U << LCD_RS_BIT);

    lcd_write_nibble(value >> 4);
    lcd_write_nibble(value & 0x0FU);
}

void lcd_init(void) {
    DDRD |= (1U << LCD_D4_BIT) | (1U << LCD_D5_BIT) | (1U << LCD_D6_BIT);
    DDRB |= (1U << LCD_D7_BIT) | (1U << LCD_RS_BIT) | (1U << LCD_E_BIT);

    PORTB &= (uint8_t)~((1U << LCD_RS_BIT) | (1U << LCD_E_BIT));
    _delay_ms(50);

    /* Sequência oficial HD44780 para entrar em modo 4 bits */
    lcd_write_nibble(0x03U);
    _delay_ms(5);
    lcd_write_nibble(0x03U);
    _delay_us(150);
    lcd_write_nibble(0x03U);
    _delay_us(150);
    lcd_write_nibble(0x02U);
    _delay_us(150);

    lcd_send_byte(0x28U, 0U); /* 4-bit, 2 linhas, matriz 5x8 */
    lcd_send_byte(0x0CU, 0U); /* Display ON, cursor OFF */
    lcd_send_byte(0x06U, 0U); /* Auto-incremento à direita */
    lcd_clear();
}

void lcd_clear(void) {
    lcd_send_byte(0x01U, 0U);
    _delay_ms(2);
    memset(g_cache, 0, sizeof(g_cache));
}

void lcd_set_cursor(uint8_t col, uint8_t row) {
    uint8_t addr = (row == 0U) ? col : (uint8_t)(0x40U + col);
    lcd_send_byte((uint8_t)(0x80U | addr), 0U);
}

void lcd_putc(char c) {
    lcd_send_byte((uint8_t)c, 1U);
}

void lcd_puts(const char *s) {
    while (*s) {
        lcd_putc(*s++);
    }
}

void lcd_print_line(uint8_t row, const char *text) {
    if (row > 1U) return;
    if (strncmp(g_cache[row], text, 16U) == 0) {
        return; /* Sem alteração -> evita flicker e economiza tempo */
    }
    lcd_set_cursor(0U, row);
    for (uint8_t i = 0; i < 16U; i++) {
        char c = text[i] ? text[i] : ' ';
        lcd_putc(c);
        g_cache[row][i] = c;
    }
    g_cache[row][16] = '\0';
}
