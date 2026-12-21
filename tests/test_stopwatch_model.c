#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/stopwatch_model.h"

#define FAKE_KEYS 300
#define FAKE_VALUE_MAX 256

static uint8_t s_values[FAKE_KEYS][FAKE_VALUE_MAX];
static size_t s_lengths[FAKE_KEYS];
static int64_t s_now_ms;

void time_ms(time_t *seconds, uint16_t *milliseconds) {
  *seconds = (time_t)(s_now_ms / 1000);
  *milliseconds = (uint16_t)(s_now_ms % 1000);
}

bool persist_exists(uint32_t key) {
  return key < FAKE_KEYS && s_lengths[key] > 0;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (key >= FAKE_KEYS || s_lengths[key] != size) return -1;
  memcpy(buffer, s_values[key], size);
  return (int)size;
}

int persist_write_data(uint32_t key, const void *buffer, size_t size) {
  if (key >= FAKE_KEYS || size > FAKE_VALUE_MAX) return -1;
  memcpy(s_values[key], buffer, size);
  s_lengths[key] = size;
  return (int)size;
}

int main(void) {
  StopwatchModel model;
  stopwatch_model_reset(&model);
  s_now_ms = 100000;
  stopwatch_model_toggle(&model, s_now_ms);
  for (int i = 1; i <= 100; ++i) {
    s_now_ms += i * 10;
    stopwatch_model_lap(&model, s_now_ms);
  }
  assert(model.running == 1);
  assert(model.lap_count == 99);
  assert(model.laps[0] == 20);
  assert(model.laps[98] == 1000);

  StopwatchModel restored;
  assert(stopwatch_model_load(&restored));
  assert(restored.running == 1);
  assert(restored.lap_count == 99);
  assert(restored.laps[0] == 20);
  assert(restored.laps[98] == 1000);
  assert(stopwatch_model_elapsed(&restored, s_now_ms + 250) ==
         stopwatch_model_elapsed(&model, s_now_ms) + 250);

  s_values[200][0] = 0;
  assert(!stopwatch_model_load(&restored));
  assert(restored.running == 0);
  assert(restored.lap_count == 0);
  assert(restored.accumulated_ms == 0);

  StopwatchModel corrected_clock;
  stopwatch_model_reset(&corrected_clock);
  stopwatch_model_toggle(&corrected_clock, 5000);
  stopwatch_model_lap(&corrected_clock, 4500);
  assert(corrected_clock.lap_count == 1);
  assert(corrected_clock.laps[0] == 0);

  stopwatch_model_reset(&corrected_clock);
  stopwatch_model_toggle(&corrected_clock, 1000);
  stopwatch_model_lap(&corrected_clock, 10000);
  stopwatch_model_toggle(&corrected_clock, 8000);
  assert(corrected_clock.accumulated_ms == 9000);
  assert(stopwatch_model_load(&restored));
  assert(!restored.running && restored.laps[0] == 9000);
  stopwatch_model_toggle(&restored, 20000);
  stopwatch_model_lap(&restored, 20500);
  assert(restored.laps[1] == 500);

  // Pausing for review does not finalize the current interval or count idle time.
  stopwatch_model_reset(&model);
  stopwatch_model_toggle(&model, 1000);
  stopwatch_model_lap(&model, 3000);
  stopwatch_model_toggle(&model, 4000);
  assert(model.lap_count == 1 && model.accumulated_ms == 3000);
  assert(stopwatch_model_load(&restored));
  stopwatch_model_toggle(&restored, 10000);
  stopwatch_model_lap(&restored, 12000);
  assert(restored.lap_count == 2 && restored.laps[1] == 3000);

  // Verify v2 writes only 2 flash chunks (keys 220..221) for 99 laps.
  memset(s_lengths, 0, sizeof(s_lengths));
  stopwatch_model_reset(&model);
  model.running = 1;
  model.started_epoch_ms = 1000;
  model.lap_count = 99;
  for (uint8_t i = 0; i < 99; ++i) model.laps[i] = (uint32_t)(i + 1) * 100u;
  assert(stopwatch_model_save(&model));
  assert(s_lengths[220] > 0 && s_lengths[221] > 0);
  assert(s_lengths[222] == 0 && s_lengths[223] == 0);
  assert(stopwatch_model_load(&restored));
  assert(restored.version == 2 && restored.lap_count == 99);
  assert(restored.laps[0] == 100 && restored.laps[98] == 9900);

  // Verify automatic v1 (int64_t, 28 laps/chunk) -> v2 (uint32_t) migration.
  typedef struct {
    uint16_t magic;
    uint8_t index;
    uint8_t count;
    int64_t values[28];
  } LapChunkV1Test;
  typedef struct {
    uint16_t version;
    uint8_t running;
    uint8_t lap_count;
    int64_t accumulated_ms;
    int64_t started_epoch_ms;
    int64_t current_lap_start_ms;
  } HeaderTest;
  memset(s_lengths, 0, sizeof(s_lengths));
  HeaderTest v1h = { .version = 1, .running = 0, .lap_count = 30,
                     .accumulated_ms = 50000, .started_epoch_ms = 0, .current_lap_start_ms = 50000 };
  persist_write_data(200, &v1h, sizeof(v1h));
  LapChunkV1Test c0 = { .magic = 0x4655, .index = 0, .count = 28 };
  for (int i = 0; i < 28; ++i) c0.values[i] = 1000 + i;
  LapChunkV1Test c1 = { .magic = 0x4655, .index = 1, .count = 2 };
  c1.values[0] = 2000;
  c1.values[1] = (int64_t)UINT32_MAX + 500;
  persist_write_data(220, &c0, sizeof(c0));
  persist_write_data(221, &c1, sizeof(c1));
  assert(stopwatch_model_load(&restored));
  assert(restored.version == 2 && restored.lap_count == 30);
  assert(restored.laps[0] == 1000 && restored.laps[27] == 1027);
  assert(restored.laps[28] == 2000 && restored.laps[29] == UINT32_MAX);

  puts("PASS: Stopwatch v2 persistence, v1->v2 migration, 2-chunk 99 laps, pause/resume intervals and clock rollback");
  return 0;
}
