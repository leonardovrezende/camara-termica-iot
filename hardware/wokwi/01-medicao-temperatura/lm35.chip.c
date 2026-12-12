// Modelo do sensor LM35 para o Wokwi (custom chip).
// Saída analógica de 10 mV/°C no pino VOUT, limitada à faixa do circuito
// básico (2..150 °C). A temperatura é ajustada pelo controle deslizante do chip.

#include "wokwi-api.h"
#include <stdlib.h>

typedef struct {
  pin_t    pin_vout;
  uint32_t attr_temp;
} chip_state_t;

static void chip_timer_event(void *user_data) {
  chip_state_t *chip = (chip_state_t *)user_data;
  float temp_c = attr_read_float(chip->attr_temp);
  if (temp_c < 2.0f) temp_c = 2.0f;
  if (temp_c > 150.0f) temp_c = 150.0f;
  pin_dac_write(chip->pin_vout, temp_c * 0.010f);
}

void chip_init(void) {
  chip_state_t *chip = malloc(sizeof(chip_state_t));
  pin_init("VS", INPUT);
  pin_init("GND", INPUT);
  chip->pin_vout  = pin_init("VOUT", ANALOG);
  chip->attr_temp = attr_init_float("temperature", 25.0f);

  timer_config_t timer_config = {
    .callback  = chip_timer_event,
    .user_data = chip,
  };
  timer_t timer = timer_init(&timer_config);
  timer_start(timer, 10000, true); // atualiza a cada 10 ms
  chip_timer_event(chip);
}
