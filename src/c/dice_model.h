#pragma once

#include <pebble.h>

typedef enum {
  DICE_COIN = 0,
  DICE_D4 = 1,
  DICE_D6 = 2,
  DICE_D10 = 3,
  DICE_D20 = 4,
  DICE_2D6 = 5,
  DICE_MODE_COUNT = 6,
} DiceMode;

typedef struct {
  uint8_t mode;
  uint8_t value1;
  uint8_t value2;
  uint32_t rng_state;
  uint16_t roll_count;
} DiceModel;

void dice_model_init(DiceModel *model, uint32_t seed);
bool dice_model_load_mode(DiceModel *model);
bool dice_model_save_mode(const DiceModel *model);
void dice_model_set_mode(DiceModel *model, DiceMode mode);
void dice_model_cycle_mode(DiceModel *model, int8_t direction);
void dice_model_roll(DiceModel *model);
uint8_t dice_model_total(const DiceModel *model);
const char *dice_model_mode_name(DiceMode mode);
