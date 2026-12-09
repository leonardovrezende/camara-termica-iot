#include "uart.h"
#include "config.h"
#include <avr/io.h>
#include <avr/interrupt.h>

#define RX_BUF_SIZE 128U
#define TX_BUF_SIZE 128U
#define RX_BUF_MASK (RX_BUF_SIZE - 1U)
#define TX_BUF_MASK (TX_BUF_SIZE - 1U)

static volatile uint8_t g_rx_buf[RX_BUF_SIZE];
static volatile uint8_t g_rx_head = 0;
static volatile uint8_t g_rx_tail = 0;

static volatile uint8_t g_tx_buf[TX_BUF_SIZE];
static volatile uint8_t g_tx_head = 0;
static volatile uint8_t g_tx_tail = 0;

static char    g_line_acc[96];
static uint8_t g_line_pos = 0;

void uart_init(uint32_t baud) {
    /* Double-speed (U2X0=1): para 38400 @ 16 MHz -> UBRR=51 (erro +0.16%) */
    uint16_t ubrr = (uint16_t)((F_CPU / (8UL * baud)) - 1UL);
    UCSR0A = (1U << U2X0);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFU);
    UCSR0C = (1U << UCSZ01) | (1U << UCSZ00); /* 8N1 */
    UCSR0B = (1U << RXEN0) | (1U << TXEN0) | (1U << RXCIE0);
}

void uart_putc(char c) {
    uint8_t next = (uint8_t)((g_tx_head + 1U) & TX_BUF_MASK);
    /* Se buffer TX estiver cheio, aguarda liberar 1 byte sem corromper */
    while (next == g_tx_tail) {
        /* aguarda ISR drenar */
    }
    g_tx_buf[g_tx_head] = (uint8_t)c;
    g_tx_head = next;
    UCSR0B |= (1U << UDRIE0);
}

void uart_puts(const char *s) {
    while (*s) {
        uart_putc(*s++);
    }
}

bool uart_available(void) {
    return g_rx_head != g_rx_tail;
}

int uart_getc(void) {
    if (g_rx_head == g_rx_tail) {
        return -1;
    }
    uint8_t c = g_rx_buf[g_rx_tail];
    g_rx_tail = (uint8_t)((g_rx_tail + 1U) & RX_BUF_MASK);
    return (int)c;
}

bool uart_readline(char *buf, uint8_t max_len) {
    while (uart_available()) {
        int ch = uart_getc();
        if (ch < 0) break;
        char c = (char)ch;
        if (c == '\r') continue;
        if (c == '\n') {
            if (g_line_pos > 0U) {
                uint8_t copy_len = g_line_pos;
                if (copy_len >= max_len) copy_len = (uint8_t)(max_len - 1U);
                for (uint8_t i = 0; i < copy_len; i++) {
                    buf[i] = g_line_acc[i];
                }
                buf[copy_len] = '\0';
                g_line_pos = 0;
                return true;
            }
            continue;
        }
        if (g_line_pos < (sizeof(g_line_acc) - 1U)) {
            g_line_acc[g_line_pos++] = c;
        } else {
            /* Linha excedeu limite: descarta até próximo \n */
            g_line_pos = 0;
        }
    }
    return false;
}

ISR(USART_RX_vect) {
    uint8_t c = UDR0;
    uint8_t next = (uint8_t)((g_rx_head + 1U) & RX_BUF_MASK);
    if (next != g_rx_tail) {
        g_rx_buf[g_rx_head] = c;
        g_rx_head = next;
    }
}

ISR(USART_UDRE_vect) {
    if (g_tx_head == g_tx_tail) {
        UCSR0B &= (uint8_t)~(1U << UDRIE0);
    } else {
        UDR0 = g_tx_buf[g_tx_tail];
        g_tx_tail = (uint8_t)((g_tx_tail + 1U) & TX_BUF_MASK);
    }
}
