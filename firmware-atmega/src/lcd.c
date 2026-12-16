#include "lcd.h"
#include "config.h"
#include <avr/io.h>
#include <util/delay.h>
#include <stdbool.h>
#include <string.h>

/* Driver HD44780 via mochila I2C PCF8574 (TWI bare metal a 100 kHz em PC4/A4 SDA e PC5/A5 SCL).
 * Mapeamento padrão das mochilas I2C de LCD 16x2:
 *   P0=RS, P1=RW, P2=E, P3=Backlight, P4=D4, P5=D5, P6=D6, P7=D7
 * Autodetecta 0x27 (PCF8574) ou 0x3F (PCF8574A) no boot; se nenhum responder,
 * marca o LCD ausente para nunca travar o laço principal nem disparar o watchdog. */

#define PCF_RS  0x01U
#define PCF_E   0x04U
#define PCF_BL  0x08U

#define TWI_TIMEOUT_LOOPS 4000U

static uint8_t g_i2c_addr    = 0x27U;
static bool    g_lcd_present = false;
static char    g_cache[2][17];

static bool twi_wait_int(void) {
    uint16_t n = TWI_TIMEOUT_LOOPS;
    while ((TWCR & (1U << TWINT)) == 0U) {
        if (--n == 0U) {
            return false;
        }
    }
    return true;
}

static void twi_init(void) {
    /* Habilita pull-ups internos em SDA (PC4) e SCL (PC5) como apoio aos pull-ups da mochila */
    PORTC |= (1U << PC4) | (1U << PC5);
    /* Prescaler = 1 (TWPS1:0 = 0), TWBR = 72 -> 16 MHz / (16 + 2*72) = 100 kHz */
    TWSR = 0x00U;
    TWBR = 72U;
    TWCR = (1U << TWEN);
}

static void twi_stop(void) {
    TWCR = (1U << TWINT) | (1U << TWEN) | (1U << TWSTO);
    uint16_t n = TWI_TIMEOUT_LOOPS;
    while ((TWCR & (1U << TWSTO)) != 0U) {
        if (--n == 0U) break;
    }
}

static bool twi_start_write(uint8_t addr7) {
    TWCR = (1U << TWINT) | (1U << TWSTA) | (1U << TWEN);
    if (!twi_wait_int()) return false;
    uint8_t st = TWSR & 0xF8U;
    if (st != 0x08U && st != 0x10U) return false;

    TWDR = (uint8_t)(addr7 << 1);
    TWCR = (1U << TWINT) | (1U << TWEN);
    if (!twi_wait_int()) return false;
    return (TWSR & 0xF8U) == 0x18U; /* SLA+W ACK */
}

static bool twi_write_byte(uint8_t data) {
    TWDR = data;
    TWCR = (1U << TWINT) | (1U << TWEN);
    if (!twi_wait_int()) return false;
    return (TWSR & 0xF8U) == 0x28U; /* DATA ACK */
}

static bool pcf_write(uint8_t byte) {
    if (!twi_start_write(g_i2c_addr)) {
        twi_stop();
        return false;
    }
    bool ok = twi_write_byte(byte);
    twi_stop();
    return ok;
}

static bool pcf_probe(uint8_t addr7) {
    bool ack = twi_start_write(addr7);
    twi_stop();
    return ack;
}

static void lcd_write_nibble(uint8_t nib, uint8_t rs_mask) {
    uint8_t base = (uint8_t)(((nib & 0x0FU) << 4) | PCF_BL | rs_mask);
    (void)pcf_write(base);
    (void)pcf_write((uint8_t)(base | PCF_E));
    _delay_us(1);
    (void)pcf_write(base);
    _delay_us(45);
}

static void lcd_send_byte(uint8_t value, uint8_t is_data) {
    if (!g_lcd_present) return;
    uint8_t rs = is_data ? PCF_RS : 0U;
    lcd_write_nibble(value >> 4, rs);
    lcd_write_nibble(value & 0x0FU, rs);
}

uint8_t lcd_get_addr(void) {
    return g_lcd_present ? g_i2c_addr : 0U;
}

void lcd_init(void) {
    twi_init();
    _delay_ms(50);

    g_lcd_present = false;
    g_i2c_addr    = 0U;

    /* Tenta 0x27 e 0x3F primeiro; se não responderem, varre toda a faixa PCF8574/A */
    static const uint8_t addrs[] = {
        0x27U, 0x3FU,
        0x20U, 0x21U, 0x22U, 0x23U, 0x24U, 0x25U, 0x26U,
        0x38U, 0x39U, 0x3AU, 0x3BU, 0x3CU, 0x3DU, 0x3EU
    };
    for (uint8_t i = 0U; i < (uint8_t)(sizeof(addrs) / sizeof(addrs[0])); i++) {
        if (pcf_probe(addrs[i])) {
            g_i2c_addr    = addrs[i];
            g_lcd_present = true;
            break;
        }
    }
    if (!g_lcd_present) {
        memset(g_cache, 0, sizeof(g_cache));
        return;
    }

    (void)pcf_write(PCF_BL);
    _delay_ms(10);

    /* Sequência oficial HD44780 para entrar em modo 4 bits */
    lcd_write_nibble(0x03U, 0U);
    _delay_ms(5);
    lcd_write_nibble(0x03U, 0U);
    _delay_us(150);
    lcd_write_nibble(0x03U, 0U);
    _delay_us(150);
    lcd_write_nibble(0x02U, 0U);
    _delay_us(150);

    lcd_send_byte(0x28U, 0U); /* 4-bit, 2 linhas, matriz 5x8 */
    lcd_send_byte(0x0CU, 0U); /* Display ON, cursor OFF */
    lcd_send_byte(0x06U, 0U); /* Auto-incremento à direita */
    lcd_clear();
}

void lcd_clear(void) {
    if (!g_lcd_present) return;
    lcd_send_byte(0x01U, 0U);
    _delay_ms(2);
    memset(g_cache, 0, sizeof(g_cache));
}

void lcd_set_cursor(uint8_t col, uint8_t row) {
    if (!g_lcd_present) return;
    uint8_t addr = (row == 0U) ? col : (uint8_t)(0x40U + col);
    lcd_send_byte((uint8_t)(0x80U | addr), 0U);
}

void lcd_putc(char c) {
    lcd_send_byte((uint8_t)c, 1U);
}

void lcd_puts(const char *s) {
    if (!g_lcd_present) return;
    while (*s) {
        lcd_putc(*s++);
    }
}

void lcd_print_line(uint8_t row, const char *text) {
    if (!g_lcd_present || row > 1U) return;
    if (strncmp(g_cache[row], text, 16U) == 0) {
        return; /* Sem alteração -> evita tráfego I2C e flicker */
    }
    lcd_set_cursor(0U, row);
    for (uint8_t i = 0; i < 16U; i++) {
        char c = text[i] ? text[i] : ' ';
        lcd_putc(c);
        g_cache[row][i] = c;
    }
    g_cache[row][16] = '\0';
}
