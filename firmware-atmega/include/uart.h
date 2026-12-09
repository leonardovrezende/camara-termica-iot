#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stdint.h>

void uart_init(uint32_t baud);
void uart_putc(char c);
void uart_puts(const char *s);
bool uart_available(void);
int  uart_getc(void);
bool uart_readline(char *buf, uint8_t max_len);

#endif /* UART_H */
