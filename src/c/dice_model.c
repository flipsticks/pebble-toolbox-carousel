#include "dice_model.h"

#include <string.h>

#define DICE_PERSIST_KEY 430

static uint32_t xorshift32(uint32_t *state) {
  uint32_t x = *state ? *state : 0x6D2B79F5u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return x;
}

static uint8_t roll_range(uint32_t *state, uint8_t sides) {
  // Multiply-high uses the strongest xorshift32 bits and avoids modulo bias/division.
  return (uint8_t)(((uint64_t)xorshift32(state) * sides) >> 32) + 1;
}

void dice_model_init(DiceModel *model, uint32_t seed) {
  memset(model, 0, sizeof(*model));
  model->mode = DICE_D6;
  model->rng_state = seed ? seed : 0x12345678u;
  dice_model_roll(model);
  model->roll_count = 0;
}

bool dice_model_load_mode(DiceModel *model) {
  uint8_t saved = 0;
  if (!persist_exists(DICE_PERSIST_KEY) ||
      persist_read_data(DICE_PERSIST_KEY, &saved, sizeof(saved)) != (int)sizeof(saved) ||
      saved >= DICE_MODE_COUNT) {
    return false;
  }
  if (model->mode != saved) {
    uint16_t prev_count = model->roll_count;
    model->mode = saved;
    dice_model_roll(model);
    model->roll_count = prev_count;
  }
  return true;
}

bool dice_model_save_mode(const DiceModel *model) {
  uint8_t mode = model->mode < DICE_MODE_COUNT ? model->mode : DICE_D6;
  return persist_write_data(DICE_PERSIST_KEY, &mode, sizeof(mode)) == (int)sizeof(mode);
}

void dice_model_set_mode(DiceModel *model, DiceMode mode) {
  uint8_t next = mode < DICE_MODE_COUNT ? (uint8_t)mode : DICE_D6;
  if (model->mode == next) return;
  model->mode = next;
  dice_model_save_mode(model);
}

void dice_model_cycle_mode(DiceModel *model, int8_t direction) {
  int8_t step = direction < 0 ? -1 : 1;
  model->mode = (uint8_t)((model->mode + step + DICE_MODE_COUNT) % DICE_MODE_COUNT);
  dice_model_save_mode(model);
}

void dice_model_roll(DiceModel *model) {
  switch ((DiceMode)model->mode) {
    case DICE_COIN:
      model->value1 = (uint8_t)((xorshift32(&model->rng_state) >> 31) & 1u);
      model->value2 = 0;
      break;
    case DICE_D4:
      model->value1 = roll_range(&model->rng_state, 4);
      model->value2 = 0;
      break;
    case DICE_D6:
    default:
      model->value1 = roll_range(&model->rng_state, 6);
      model->value2 = 0;
      break;
    case DICE_D10:
      model->value1 = roll_range(&model->rng_state, 10);
      model->value2 = 0;
      break;
    case DICE_D20:
      model->value1 = roll_range(&model->rng_state, 20);
      model->value2 = 0;
      break;
    case DICE_2D6:
      model->value1 = roll_range(&model->rng_state, 6);
      model->value2 = roll_range(&model->rng_state, 6);
      break;
  }
  model->roll_count++;
}

uint8_t dice_model_total(const DiceModel *model) {
  return model->mode == DICE_2D6 ? (uint8_t)(model->value1 + model->value2) : model->value1;
}

const char *dice_model_mode_name(DiceMode mode) {
  switch (mode) {
    case DICE_COIN: return "COIN";
    case DICE_D4: return "D4";
    case DICE_D6: return "D6";
    case DICE_D10: return "D10";
    case DICE_D20: return "D20";
    case DICE_2D6: return "2D6";
    default: return "D6";
  }
}
