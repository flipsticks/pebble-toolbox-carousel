#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/settings.h"

static uint8_t s_value[256];
static size_t s_length;

int persist_get_size(uint32_t key) {
  return key == 300 && s_length ? (int)s_length : -1;
}

bool persist_exists(uint32_t key) {
  return key == 300 && s_length > 0;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (key != 300 || size != s_length) return -1;
  memcpy(buffer, s_value, size);
  return (int)size;
}

int persist_write_data(uint32_t key, const void *buffer, size_t size) {
  if (key != 300 || size > sizeof(s_value)) return -1;
  memcpy(s_value, buffer, size);
  s_length = size;
  return (int)size;
}

typedef struct {
  uint16_t version;
  uint8_t tile_order[7];
  uint8_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
  uint32_t splash_color;
  uint8_t pomo_work_min;
  uint8_t pomo_break_min;
  uint8_t pomo_long_break_min;
  uint8_t pomo_rounds;
} LegacyV3;

typedef struct {
  uint16_t version;
  uint8_t tile_order[10];
  uint16_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
  uint32_t splash_color;
  uint8_t pomo_work_min;
  uint8_t pomo_break_min;
  uint8_t pomo_long_break_min;
  uint8_t pomo_rounds;
  uint8_t speaker_chime;
  uint8_t speaker_volume;
  uint8_t touch_enabled;
  uint8_t metro_bpm;
  uint8_t metro_mode;
} LegacyV4;

typedef struct {
  uint16_t version;
  uint8_t tile_order[10];
  uint16_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
  uint32_t splash_color;
  uint8_t pomo_work_min;
  uint8_t pomo_break_min;
  uint8_t pomo_long_break_min;
  uint8_t pomo_rounds;
  uint8_t speaker_chime;
  uint8_t speaker_volume;
  uint8_t touch_enabled;
  uint8_t metro_bpm;
  uint8_t metro_mode;
  uint8_t back_mode;
} LegacyV5;

typedef struct {
  uint16_t version;
  uint8_t tile_order[9];
  uint16_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
  uint32_t splash_color;
  uint8_t pomo_work_min;
  uint8_t pomo_break_min;
  uint8_t pomo_long_break_min;
  uint8_t pomo_rounds;
  uint8_t speaker_chime;
  uint8_t speaker_volume;
  uint8_t touch_enabled;
  uint8_t metro_bpm;
  uint8_t metro_mode;
  uint8_t back_mode;
} LegacyV6;

int main(void) {
  assert(sizeof(FlipSettings) <= 256);
  assert(sizeof(FlipSettings) != sizeof(LegacyV6));

  FlipSettings settings;
  flip_settings_default(&settings);
  assert(FLIP_TILE_COUNT == 12 && FLIP_TILE_ALL_MASK == 0x0FFFu);
  for (uint8_t i = 0; i < FLIP_TILE_COUNT; ++i) assert(settings.tile_order[i] == i);
  assert(settings.enabled_mask == FLIP_TILE_ALL_MASK);
  assert(settings.linger_ms == 1500);
  assert(settings.version == 8 && settings.splash_color == 0);
  assert(flip_settings_splash_uses_white(&settings));
  assert(settings.quick_minutes[0] == 5 && settings.quick_minutes[1] == 10 &&
         settings.quick_minutes[2] == 15);
  assert(settings.pomo_work_min == 25 && settings.pomo_break_min == 5 &&
         settings.pomo_long_break_min == 15 && settings.pomo_rounds == 4);
  assert(settings.speaker_chime == 1 && settings.speaker_volume == 80 &&
         settings.touch_enabled == 1 && settings.metro_bpm == 120 && settings.metro_mode == 0 &&
         settings.back_mode == FLIP_BACK_WATCHFACE);
  assert(settings.interval_work_sec == 30 && settings.interval_rest_sec == 15 &&
         settings.interval_rounds == 6 && settings.tip_default_pct == 15);
  assert(strcmp(settings.wc_label[0], "LONDON") == 0 && settings.wc_offset_min[0] == 0);
  assert(strcmp(settings.wc_label[1], "SYDNEY") == 0 && settings.wc_offset_min[1] == 660);
  assert(strcmp(settings.wc_label[2], "NEW YORK") == 0 && settings.wc_offset_min[2] == -300);

  settings.tile_order[0] = 2;
  settings.tile_order[1] = 2;
  settings.tile_order[2] = 99;
  settings.enabled_mask = 0;
  settings.linger_ms = 40;
  settings.quick_minutes[0] = 0;
  settings.quick_minutes[1] = 99;
  settings.vibration = 99;
  settings.pomo_work_min = 1;
  settings.pomo_break_min = 99;
  settings.pomo_long_break_min = 2;
  settings.pomo_rounds = 1;
  settings.speaker_volume = 5;
  settings.metro_bpm = 10;
  settings.metro_mode = 9;
  settings.back_mode = 99;
  settings.interval_work_sec = 2;
  settings.interval_rest_sec = 999;
  settings.interval_rounds = 50;
  settings.tip_default_pct = 99;
  settings.wc_offset_min[0] = -999;
  settings.wc_offset_min[1] = 999;
  strcpy(settings.wc_label[0], "  tokyo! ");
  strcpy(settings.wc_label[1], "   ");
  flip_settings_sanitize(&settings);
  assert(settings.tile_order[0] == 2);
  assert(settings.enabled_mask == 0x0001u);
  assert(settings.linger_ms == 500);
  assert(settings.quick_minutes[0] == 1 && settings.quick_minutes[1] == 60);
  assert(settings.vibration == FLIP_VIBE_SYSTEM);
  assert(settings.pomo_work_min == 5 && settings.pomo_break_min == 30 &&
         settings.pomo_long_break_min == 5 && settings.pomo_rounds == 2);
  assert(settings.speaker_volume == 10 && settings.metro_bpm == 30 && settings.metro_mode == 0 &&
         settings.back_mode == FLIP_BACK_WATCHFACE);
  assert(settings.interval_work_sec == 5 && settings.interval_rest_sec == 180 &&
         settings.interval_rounds == 20 && settings.tip_default_pct == 30);
  assert(settings.wc_offset_min[0] == -720 && settings.wc_offset_min[1] == 840);
  assert(strcmp(settings.wc_label[0], "TOKYO") == 0);
  assert(strcmp(settings.wc_label[1], "SYDNEY") == 0);
  settings.back_mode = FLIP_BACK_STEP;
  flip_settings_sanitize(&settings);
  assert(settings.back_mode == FLIP_BACK_STEP);
  assert(flip_settings_save(&settings));

  FlipSettings restored;
  assert(flip_settings_load(&restored));
  assert(memcmp(&settings, &restored, sizeof(settings)) == 0);

  // Exact v1 wire record -> v7 migration
  const uint8_t legacy_v1[] = {1,0, 2,0,1, 5, 0xC4,0x09, 2,7,45, 3};
  memcpy(s_value, legacy_v1, sizeof(legacy_v1));
  s_length = sizeof(legacy_v1);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.splash_color == 0);
  assert(restored.tile_order[0] == 2 && restored.tile_order[1] == 0 && restored.tile_order[2] == 1 &&
         restored.tile_order[3] == 3 && restored.tile_order[11] == 11);
  assert(restored.enabled_mask == (uint16_t)(5u | 0x0FF8u) && restored.linger_ms == 2500);
  assert(restored.interval_work_sec == 30 && restored.tip_default_pct == 15);

  // Exact v2 wire record -> v7 migration
  const uint8_t legacy_v2[] = {2,0, 1,2,0, 3, 0xE8,0x03, 4,8,12, 2, 0x55,0x55,0xFF,0x00};
  memcpy(s_value, legacy_v2, sizeof(legacy_v2));
  s_length = sizeof(legacy_v2);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.splash_color == 0xFF5555);
  assert(restored.enabled_mask == (uint16_t)(3u | 0x0FF8u) && restored.linger_ms == 1000);

  // Exact v3 wire record -> v7 migration
  LegacyV3 v3 = {
      .version = 3,
      .tile_order = {6, 5, 4, 3, 2, 1, 0},
      .enabled_mask = 0x55,
      .linger_ms = 2200,
      .quick_minutes = {3, 6, 9},
      .vibration = 1,
      .splash_color = 0x0055FF,
      .pomo_work_min = 50,
      .pomo_break_min = 10,
      .pomo_long_break_min = 20,
      .pomo_rounds = 3,
  };
  memcpy(s_value, &v3, sizeof(v3));
  s_length = sizeof(v3);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.splash_color == 0x0055FF);
  assert(restored.tile_order[0] == 6 && restored.tile_order[6] == 0 &&
         restored.tile_order[9] == 9 && restored.tile_order[11] == 11);
  assert(restored.enabled_mask == (uint16_t)(0x55u | 0x0F80u));

  // Exact 36-byte v4 -> v7 migration (old tile 9 removed, new 9..11 appended & enabled)
  LegacyV4 v4 = {
      .version = 4,
      .tile_order = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0},
      .enabled_mask = 0x02AAu,
      .linger_ms = 1800,
      .quick_minutes = {2, 5, 10},
      .vibration = 2,
      .splash_color = 0x00AAFF,
      .pomo_work_min = 45,
      .pomo_break_min = 8,
      .pomo_long_break_min = 20,
      .pomo_rounds = 5,
      .speaker_chime = 0,
      .speaker_volume = 55,
      .touch_enabled = 0,
      .metro_bpm = 96,
      .metro_mode = 2,
  };
  memcpy(s_value, &v4, sizeof(v4));
  s_length = sizeof(v4);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.tile_order[0] == 8 && restored.tile_order[8] == 0 &&
         restored.tile_order[9] == 9 && restored.tile_order[11] == 11 &&
         restored.enabled_mask == 0x0EAAu && restored.metro_bpm == 96 &&
         restored.back_mode == FLIP_BACK_WATCHFACE);

  // Exact 36-byte v5 -> v7 migration
  LegacyV5 v5 = {
      .version = 5,
      .tile_order = {7, 9, 0, 1, 2, 3, 4, 5, 6, 8},
      .enabled_mask = 0x03FFu,
      .linger_ms = 1400,
      .quick_minutes = {3, 5, 10},
      .vibration = 1,
      .splash_color = 0x55FFAA,
      .pomo_work_min = 30,
      .pomo_break_min = 5,
      .pomo_long_break_min = 15,
      .pomo_rounds = 4,
      .speaker_chime = 1,
      .speaker_volume = 70,
      .touch_enabled = 1,
      .metro_bpm = 110,
      .metro_mode = 1,
      .back_mode = FLIP_BACK_STEP,
  };
  memcpy(s_value, &v5, sizeof(v5));
  s_length = sizeof(v5);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.tile_order[0] == 7 && restored.tile_order[1] == 0 &&
         restored.tile_order[8] == 8 && restored.tile_order[9] == 9 &&
         restored.enabled_mask == 0x0FFFu && restored.back_mode == FLIP_BACK_STEP);

  // Exact 36-byte v6 -> v7 migration
  LegacyV6 v6 = {
      .version = 6,
      .tile_order = {8, 7, 6, 5, 4, 3, 2, 1, 0},
      .enabled_mask = 0x0155u,
      .linger_ms = 1200,
      .quick_minutes = {5, 10, 20},
      .vibration = 0,
      .splash_color = 0xFF0055,
      .pomo_work_min = 25,
      .pomo_break_min = 5,
      .pomo_long_break_min = 15,
      .pomo_rounds = 4,
      .speaker_chime = 1,
      .speaker_volume = 85,
      .touch_enabled = 1,
      .metro_bpm = 128,
      .metro_mode = 0,
      .back_mode = FLIP_BACK_CAROUSEL,
  };
  memcpy(s_value, &v6, sizeof(v6));
  s_length = sizeof(v6);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.tile_order[0] == 8 && restored.tile_order[8] == 0 &&
         restored.tile_order[9] == 9 && restored.tile_order[10] == 10 && restored.tile_order[11] == 11 &&
         restored.enabled_mask == 0x0F55u && restored.back_mode == FLIP_BACK_CAROUSEL &&
         restored.interval_work_sec == 30 && restored.tip_default_pct == 15);

  // Exact v7 (v2.2.0) wire record -> v8 migration
  typedef struct {
    uint16_t version;
    uint8_t tile_order[12];
    uint16_t enabled_mask;
    uint16_t linger_ms;
    uint8_t quick_minutes[3];
    uint8_t vibration;
    uint32_t splash_color;
    uint8_t pomo_work_min;
    uint8_t pomo_break_min;
    uint8_t pomo_long_break_min;
    uint8_t pomo_rounds;
    uint8_t speaker_chime;
    uint8_t speaker_volume;
    uint8_t touch_enabled;
    uint8_t metro_bpm;
    uint8_t metro_mode;
    uint8_t back_mode;
    uint16_t interval_work_sec;
    uint16_t interval_rest_sec;
    uint8_t interval_rounds;
    uint8_t tip_default_pct;
    int16_t wc_offset_min[FLIP_WC_CITY_COUNT];
    char wc_label[FLIP_WC_CITY_COUNT][FLIP_WC_LABEL_LEN];
  } LegacyV7;
  assert(sizeof(FlipSettings) != sizeof(LegacyV7));
  LegacyV7 v7 = {
      .version = 7,
      .tile_order = {11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0},
      .enabled_mask = 0x0A55u,
      .linger_ms = 2200,
      .quick_minutes = {3, 7, 20},
      .vibration = FLIP_VIBE_DOUBLE,
      .splash_color = 0x0055AA,
      .pomo_work_min = 50,
      .pomo_break_min = 10,
      .pomo_long_break_min = 25,
      .pomo_rounds = 3,
      .speaker_chime = 0,
      .speaker_volume = 60,
      .touch_enabled = 1,
      .metro_bpm = 140,
      .metro_mode = 2,
      .back_mode = FLIP_BACK_STEP,
      .interval_work_sec = 45,
      .interval_rest_sec = 20,
      .interval_rounds = 8,
      .tip_default_pct = 20,
      .wc_offset_min = {660, 0, -480},
      .wc_label = {"SYDNEY", "LONDON", "LA"},
  };
  memcpy(s_value, &v7, sizeof(v7));
  s_length = sizeof(v7);
  assert(flip_settings_load(&restored));
  assert(restored.version == 8 && restored.tile_order[0] == 11 && restored.tile_order[11] == 0 &&
         restored.tile_order[12] == 12 && restored.tile_order[19] == 19 &&
         restored.enabled_mask == 0x0A55u && restored.linger_ms == 2200 &&
         restored.splash_color == 0x0055AA && restored.interval_work_sec == 45 &&
         restored.tip_default_pct == 20 && restored.wc_offset_min[0] == 660 &&
         strcmp(restored.wc_label[0], "SYDNEY") == 0 && strcmp(restored.wc_label[2], "LA") == 0);

  s_length = 3;
  assert(!flip_settings_load(&restored) && restored.version == 8);
  s_length = sizeof(FlipSettings) + 1;
  assert(!flip_settings_load(&restored));
  flip_settings_default(&settings);
  settings.version = 99;
  assert(flip_settings_save(&settings));
  assert(!flip_settings_load(&restored) && restored.version == 8);
  s_length = 0;
  assert(!flip_settings_load(&restored) && restored.splash_color == 0);
  printf("PASS: settings v8 (sizeof=%zu B), migrations v1-v7->v8, 12+8 tiles, repairs, persistence\n",
         sizeof(FlipSettings));
  return 0;
}
