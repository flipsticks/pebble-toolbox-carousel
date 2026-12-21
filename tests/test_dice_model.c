#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/dice_model.h"

static uint8_t s_mode_byte;
static size_t s_length;

bool persist_exists(uint32_t key) {
  return key == 430 && s_length > 0;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (key != 430 || size != s_length) return -1;
  memcpy(buffer, &s_mode_byte, size);
  return (int)size;
}

int persist_write_data(uint32_t key, const void *buffer, size_t size) {
  if (key != 430 || size != sizeof(s_mode_byte)) return -1;
  memcpy(&s_mode_byte, buffer, size);
  s_length = size;
  return (int)size;
}

int main(void) {
  DiceModel dice;
  dice_model_init(&dice, 0xCAFEBABEu);
  assert(dice.mode == DICE_D6 && dice.roll_count == 0);

  const uint8_t mins[] = {0, 1, 1, 1, 1, 1};
  const uint8_t maxs[] = {1, 4, 6, 10, 20, 6};

  for (int m = 0; m < DICE_MODE_COUNT; ++m) {
    dice_model_set_mode(&dice, (DiceMode)m);
    uint8_t seen_lo = 255, seen_hi = 0;
    for (int i = 0; i < 1000; ++i) {
      dice_model_roll(&dice);
      assert(dice.value1 >= mins[m] && dice.value1 <= maxs[m]);
      if (m == DICE_2D6) {
        assert(dice.value2 >= 1 && dice.value2 <= 6);
        assert(dice_model_total(&dice) == dice.value1 + dice.value2);
      } else {
        assert(dice.value2 == 0);
        assert(dice_model_total(&dice) == dice.value1);
      }
      if (dice.value1 < seen_lo) seen_lo = dice.value1;
      if (dice.value1 > seen_hi) seen_hi = dice.value1;
    }
    assert(seen_lo == mins[m] && seen_hi == maxs[m]);
  }

  dice_model_set_mode(&dice, DICE_COIN);
  dice_model_cycle_mode(&dice, -1);
  assert(dice.mode == DICE_2D6);
  dice_model_cycle_mode(&dice, 1);
  assert(dice.mode == DICE_COIN);
  dice_model_set_mode(&dice, DICE_D20);

  DiceModel restored;
  dice_model_init(&restored, 1);
  assert(dice_model_load_mode(&restored) && restored.mode == DICE_D20);

  s_mode_byte = 99;
  assert(!dice_model_load_mode(&restored));

  puts("PASS: Dice & Coin bounds, 2D6 totals, mode cycling, and mode persistence");
  return 0;
}
