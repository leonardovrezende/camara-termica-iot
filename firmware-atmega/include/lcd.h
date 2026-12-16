#ifndef LCD_H
#define LCD_H

#include <stdint.h>

void    lcd_init(void);
uint8_t lcd_get_addr(void);
void    lcd_clear(void);
void lcd_set_cursor(uint8_t col, uint8_t row);
void lcd_putc(char c);
void lcd_puts(const char *s);
void lcd_print_line(uint8_t row, const char *text);

#endif /* LCD_H */
