#include "world_clock_model.h"

#include <string.h>

#define WORLD_CLOCK_SCHEMA_VERSION 1
#define WORLD_CLOCK_PERSIST_KEY 470

typedef struct {
  uint16_t version;
  uint8_t selected;
  uint8_t pad;
} WorldClockPersist;

void world_clock_model_reset(WorldClockModel *model) {
  memset(model, 0, sizeof(*model));
  model->version = WORLD_CLOCK_SCHEMA_VERSION;
}

bool world_clock_model_load(WorldClockModel *model) {
  world_clock_model_reset(model);
  WorldClockPersist stored;
  if (!persist_exists(WORLD_CLOCK_PERSIST_KEY) ||
      persist_read_data(WORLD_CLOCK_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      stored.version != WORLD_CLOCK_SCHEMA_VERSION ||
      stored.selected >= WORLD_CLOCK_CITY_COUNT) {
    return false;
  }
  model->selected = stored.selected;
  return true;
}

bool world_clock_model_save(const WorldClockModel *model) {
  WorldClockPersist stored = {
      .version = WORLD_CLOCK_SCHEMA_VERSION,
      .selected = model->selected < WORLD_CLOCK_CITY_COUNT ? model->selected : 0,
      .pad = 0,
  };
  return persist_write_data(WORLD_CLOCK_PERSIST_KEY, &stored, sizeof(stored)) == (int)sizeof(stored);
}

void world_clock_model_cycle_city(WorldClockModel *model, int8_t dir) {
  int8_t step = dir < 0 ? -1 : 1;
  model->selected = (uint8_t)((model->selected + step + WORLD_CLOCK_CITY_COUNT) % WORLD_CLOCK_CITY_COUNT);
}

bool world_clock_model_adjust_scrub(WorldClockModel *model, int8_t delta) {
  int16_t next = (int16_t)model->scrub_hours + delta;
  if (next < WORLD_CLOCK_MIN_SCRUB) next = WORLD_CLOCK_MIN_SCRUB;
  if (next > WORLD_CLOCK_MAX_SCRUB) next = WORLD_CLOCK_MAX_SCRUB;
  if ((int8_t)next == model->scrub_hours) return false;
  model->scrub_hours = (int8_t)next;
  return true;
}

void world_clock_model_toggle_scrub(WorldClockModel *model) {
  if (model->scrubbing) {
    model->scrubbing = 0;
    model->scrub_hours = 0;
  } else {
    model->scrubbing = 1;
  }
}

void world_clock_compute(time_t utc_now, int16_t home_offset_min, int16_t city_offset_min,
                         int8_t scrub_hours, WorldClockView *out) {
  if (!out) return;
  int64_t adj_sec = (int64_t)utc_now + ((int64_t)city_offset_min + (int64_t)scrub_hours * 60) * 60;
  // Shift by exact multiples of 1 week (604800s) into [0, UINT32_MAX] so weekday mod 7 is
  // preserved and Cortex-M4 hardware 32-bit udiv handles the math without 64-bit libgcc division.
  while (adj_sec < 0) adj_sec += 604800LL * 52;
  while (adj_sec > 4294967295LL) adj_sec -= 604800LL * 5200;
  uint32_t u = (uint32_t)adj_sec;
  uint32_t days = u / 86400u;
  uint32_t sec_of_day = u % 86400u;
  // 1970-01-01 was Thursday (wday = 4, where 0 = SUN).
  out->hour24 = (uint8_t)(sec_of_day / 3600u);
  out->minute = (uint8_t)((sec_of_day % 3600u) / 60u);
  out->wday = (uint8_t)((days + 4u) % 7u);
  out->is_day = out->hour24 >= 6 && out->hour24 < 19;
  out->diff_min = (int16_t)(city_offset_min - home_offset_min);
}

void world_clock_format_offset(int16_t diff_min, char *buf, size_t len) {
  if (!buf || len == 0) return;
  if (diff_min == 0) {
    snprintf(buf, len, "HOME");
    return;
  }
  char sign = diff_min > 0 ? '+' : '-';
  int16_t abs_min = diff_min > 0 ? diff_min : (int16_t)(-diff_min);
  int16_t h = abs_min / 60;
  int16_t m = abs_min % 60;
  if (m == 0) snprintf(buf, len, "%c%dH", sign, (int)h);
  else snprintf(buf, len, "%c%d:%02d", sign, (int)h, (int)m);
}

const char *world_clock_wday_name(uint8_t wday) {
  static const char *const k_days[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  return k_days[wday % 7];
}
