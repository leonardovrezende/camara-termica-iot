// Modelo do sensor LM35 para o Wokwi (custom chip).
// Saída analógica de 10 mV/°C no pino VOUT (circuito básico: 2..150 °C).
// Com VS desconectado (< 4 V) a saída vai a 0 V, como o sensor real sem alimentação.

#include "wokwi-api.h"
#include <stdlib.h>

typedef struct {
  pin_t    pin_vs;
  pin_t    pin_vout;
  uint32_t attr_temp;
} chip_state_t;

static void chip_timer_event(void *user_data) {
  chip_state_t *chip = (chip_state_t *)user_data;
  float temp_c = attr_read_float(chip->attr_temp);
  float vs     = pin_adc_read(chip->pin_vs);
  float vout   = 0.0f;
  if (vs >= 4.0f) {
    if (temp_c < 2.0f) temp_c = 2.0f;     // limite inferior do circuito básico
    if (temp_c > 150.0f) temp_c = 150.0f;
    vout = temp_c * 0.010f;
  }
  pin_dac_write(chip->pin_vout, vout);
}

void chip_init(void) {
  chip_state_t *chip = malloc(sizeof(chip_state_t));
  chip->pin_vs    = pin_init("VS", ANALOG);
  chip->pin_vout  = pin_init("VOUT", ANALOG);
  pin_init("GND", INPUT);
  chip->attr_temp = attr_init_float("temperature", 25.0f);

  const timer_config_t timer_config = {
    .callback  = chip_timer_event,
    .user_data = chip,
  };
  timer_t timer = timer_init(&timer_config);
  timer_start(timer, 10000, true); // atualiza a cada 10 ms
  chip_timer_event(chip);
}
