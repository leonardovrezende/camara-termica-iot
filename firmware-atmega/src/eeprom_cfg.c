#include "eeprom_cfg.h"
#include <avr/eeprom.h>
#include <stddef.h>

#define CFG_MAGIC 0xCA3CU /* v3: só ganhos e setpoint (registros antigos são descartados) */

typedef struct {
    uint16_t        magic;
    persisted_cfg_t data;
    uint8_t         checksum;
} eeprom_record_t;

static eeprom_record_t EEMEM g_ee_record;

static uint8_t calc_xor(const uint8_t *bytes, uint8_t len) {
    uint8_t cs = 0x5AU;
    for (uint8_t i = 0; i < len; i++) {
        cs ^= bytes[i];
    }
    return cs;
}

bool eeprom_cfg_load(persisted_cfg_t *cfg) {
    eeprom_record_t rec;
    eeprom_read_block(&rec, &g_ee_record, sizeof(rec));
    if (rec.magic != CFG_MAGIC) {
        return false;
    }
    uint8_t expected = calc_xor((const uint8_t *)&rec.data, (uint8_t)sizeof(rec.data));
    if (rec.checksum != expected) {
        return false;
    }
    *cfg = rec.data;
    return true;
}

void eeprom_cfg_save(const persisted_cfg_t *cfg) {
    eeprom_record_t rec;
    rec.magic    = CFG_MAGIC;
    rec.data     = *cfg;
    rec.checksum = calc_xor((const uint8_t *)&rec.data, (uint8_t)sizeof(rec.data));
    eeprom_update_block(&rec, &g_ee_record, sizeof(rec));
}
