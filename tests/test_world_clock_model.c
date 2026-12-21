#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/world_clock_model.h"

static uint8_t s_buf[32];
static size_t s_len;

bool persist_exists(uint32_t key) { return key == 470 && s_len > 0; }
int persist_read_data(uint32_t key, void *buf, size_t size) {
  if (key != 470 || size != s_len) return -1;
  memcpy(buf, s_buf, size);
  return (int)size;
}
int persist_write_data(uint32_t key, const void *buf, size_t size) {
  if (key != 470 || size > sizeof(s_buf)) return -1;
  memcpy(s_buf, buf, size);
  s_len = size;
  return (int)size;
}

int main(void) {
  // 2026-12-20 11:42:00 UTC is Sunday (wday = 0)
  time_t sun_utc = 1797766920; // 2026-12-20 11:42:00 UTC
  WorldClockView v;
  // Sanity: compute exact wday from known epoch 0 = 1970-01-01 00:00:00 Thu
  world_clock_compute(0, 0, 0, 0, &v);
  assert(v.hour24 == 0 && v.minute == 0 && v.wday == 4 && !v.is_day && v.diff_min == 0);

  // Day rollover backward across midnight & week boundary (Sun 00:30 -> Sat 23:30)
  time_t sun_0030 = 3 * 86400 + 30 * 60; // 1970-01-04 00:30 UTC (SUN)
  world_clock_compute(sun_0030, 0, -60, 0, &v);
  assert(v.hour24 == 23 && v.minute == 30 && v.wday == 6 && !v.is_day && v.diff_min == -60);

  // Day rollover forward (Sat 23:30 -> Sun 01:30)
  time_t sat_2330 = 2 * 86400 + 23 * 3600 + 30 * 60; // 1970-01-03 23:30 UTC (SAT)
  world_clock_compute(sat_2330, 0, 120, 0, &v);
  assert(v.hour24 == 1 && v.minute == 30 && v.wday == 0 && !v.is_day && v.diff_min == 120);

  // Half-hour offset (Adelaide UTC+9:30 = +570 min) from 11:42 -> 21:12
  world_clock_compute(sun_utc, 660, 570, 0, &v);
  assert(v.hour24 == 21 && v.minute == 12 && !v.is_day && v.diff_min == -90);

  // Scrubbing +3h shifts 11:42 -> 14:42 (daytime)
  world_clock_compute(sun_utc, 660, 0, 3, &v);
  assert(v.hour24 == 14 && v.minute == 42 && v.is_day && v.diff_min == -660);

  char buf[16];
  world_clock_format_offset(0, buf, sizeof(buf));
  assert(strcmp(buf, "HOME") == 0);
  world_clock_format_offset(660, buf, sizeof(buf));
  assert(strcmp(buf, "+11H") == 0);
  world_clock_format_offset(-300, buf, sizeof(buf));
  assert(strcmp(buf, "-5H") == 0);
  world_clock_format_offset(330, buf, sizeof(buf));
  assert(strcmp(buf, "+5:30") == 0);
  world_clock_format_offset(-210, buf, sizeof(buf));
  assert(strcmp(buf, "-3:30") == 0);
  assert(strcmp(world_clock_wday_name(0), "SUN") == 0);
  assert(strcmp(world_clock_wday_name(6), "SAT") == 0);

  WorldClockModel m;
  assert(!world_clock_model_load(&m));
  assert(m.selected == 0 && m.scrubbing == 0 && m.scrub_hours == 0);
  world_clock_model_cycle_city(&m, -1);
  assert(m.selected == 2);
  world_clock_model_cycle_city(&m, 1);
  assert(m.selected == 0);
  world_clock_model_cycle_city(&m, 1);
  assert(m.selected == 1);

  world_clock_model_toggle_scrub(&m);
  assert(m.scrubbing == 1);
  assert(world_clock_model_adjust_scrub(&m, 10) && m.scrub_hours == 10);
  assert(world_clock_model_adjust_scrub(&m, 10) && m.scrub_hours == 12);
  assert(!world_clock_model_adjust_scrub(&m, 1));
  assert(world_clock_model_adjust_scrub(&m, -30) && m.scrub_hours == -12);
  world_clock_model_toggle_scrub(&m);
  assert(m.scrubbing == 0 && m.scrub_hours == 0);

  assert(world_clock_model_save(&m));
  WorldClockModel restored;
  assert(world_clock_model_load(&restored));
  assert(restored.selected == 1 && restored.scrubbing == 0 && restored.scrub_hours == 0);

  s_buf[2] = 9;
  assert(!world_clock_model_load(&restored));
  assert(restored.selected == 0);

  puts("PASS: world clock pure-int UTC/offset/rollover/half-hour/scrub/persist");
  return 0;
}
