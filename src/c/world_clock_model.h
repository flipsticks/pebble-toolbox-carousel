#pragma once

#include <pebble.h>

#define WORLD_CLOCK_CITY_COUNT 3
#define WORLD_CLOCK_MIN_SCRUB -12
#define WORLD_CLOCK_MAX_SCRUB 12

typedef struct {
  uint16_t version;
  uint8_t selected;
  int8_t scrub_hours;
  uint8_t scrubbing;
  uint8_t pad;
} WorldClockModel;

typedef struct {
  uint8_t hour24;
  uint8_t minute;
  uint8_t wday;
  bool is_day;
  int16_t diff_min;
} WorldClockView;

void world_clock_model_reset(WorldClockModel *model);
bool world_clock_model_load(WorldClockModel *model);
bool world_clock_model_save(const WorldClockModel *model);
void world_clock_model_cycle_city(WorldClockModel *model, int8_t dir);
bool world_clock_model_adjust_scrub(WorldClockModel *model, int8_t delta);
void world_clock_model_toggle_scrub(WorldClockModel *model);
void world_clock_compute(time_t utc_now, int16_t home_offset_min, int16_t city_offset_min,
                         int8_t scrub_hours, WorldClockView *out);
void world_clock_format_offset(int16_t diff_min, char *buf, size_t len);
const char *world_clock_wday_name(uint8_t wday);
