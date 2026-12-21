#pragma once

#include <pebble.h>

#define STOPWATCH_MAX_LAPS 99

typedef struct {
  uint16_t version;
  uint8_t running;
  uint8_t lap_count;
  int64_t accumulated_ms;
  int64_t started_epoch_ms;
  int64_t current_lap_start_ms;
  uint32_t laps[STOPWATCH_MAX_LAPS];
} StopwatchModel;

int64_t stopwatch_now_ms(void);
void stopwatch_model_reset(StopwatchModel *model);
bool stopwatch_model_load(StopwatchModel *model);
bool stopwatch_model_save(const StopwatchModel *model);
int64_t stopwatch_model_elapsed(const StopwatchModel *model, int64_t now_ms);
void stopwatch_model_toggle(StopwatchModel *model, int64_t now_ms);
void stopwatch_model_lap(StopwatchModel *model, int64_t now_ms);
