#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/tally_model.h"

static uint8_t s_value[128];
static size_t s_length;

bool persist_exists(uint32_t key) {
  return key == 410 && s_length > 0;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (key != 410 || size != s_length) return -1;
  memcpy(buffer, s_value, size);
  return (int)size;
}

int persist_write_data(uint32_t key, const void *buffer, size_t size) {
  if (key != 410 || size > sizeof(s_value)) return -1;
  memcpy(s_value, buffer, size);
  s_length = size;
  return (int)size;
}

int main(void) {
  TallyModel tally;
  assert(!tally_model_load(&tally));
  assert(tally.active == 0 && tally_model_total(&tally) == 0);

  assert(tally_model_increment(&tally));
  assert(tally_model_increment(&tally));
  assert(tally.counts[0] == 2);
  assert(tally_model_decrement(&tally));
  assert(tally.counts[0] == 1);
  assert(tally_model_decrement(&tally));
  assert(tally.counts[0] == 0);
  assert(!tally_model_decrement(&tally));

  tally_model_next_slot(&tally);
  assert(tally.active == 1);
  tally.counts[1] = TALLY_MAX_VALUE;
  assert(!tally_model_increment(&tally));
  tally_model_next_slot(&tally);
  assert(tally.active == 2);
  assert(tally_model_increment(&tally));
  assert(tally_model_total(&tally) == TALLY_MAX_VALUE + 1);
  tally_model_next_slot(&tally);
  assert(tally.active == 0);

  TallyModel restored;
  assert(tally_model_load(&restored));
  assert(memcmp(&tally, &restored, sizeof(tally)) == 0);

  tally_model_next_slot(&restored);
  tally_model_reset_active(&restored);
  assert(restored.counts[1] == 0 && restored.counts[2] == 1);

  s_value[0] = 99;
  assert(!tally_model_load(&restored));
  assert(restored.counts[2] == 0);

  puts("PASS: Tally counter slots, bounds clamping, persistence, and corruption handling");
  return 0;
}
