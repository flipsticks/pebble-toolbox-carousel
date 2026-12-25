#pragma once

#include <pebble.h>

#define FLIP_TILE_COUNT 12
#define FLIP_CUSTOM_APP_MAX 8
#define FLIP_TOTAL_TILE_COUNT (FLIP_TILE_COUNT + FLIP_CUSTOM_APP_MAX)
#define FLIP_TILE_ALL_MASK 0x0FFFu
#define FLIP_TOTAL_TILE_MASK 0x0FFFFFu
#define FLIP_CUSTOM_LABEL_LEN 15
#define FLIP_CUSTOM_ICON_COUNT 25
#define FLIP_WC_CITY_COUNT 3
#define FLIP_WC_LABEL_LEN 10

typedef enum {
  FLIP_VIBE_SYSTEM = 0,
  FLIP_VIBE_LONG = 1,
  FLIP_VIBE_DOUBLE = 2,
  FLIP_VIBE_TRIPLE = 3,
  FLIP_VIBE_NONE = 4,
} FlipVibration;

typedef enum {
  FLIP_BACK_WATCHFACE = 0,
  FLIP_BACK_CAROUSEL = 1,
  FLIP_BACK_STEP = 2,
} FlipBackMode;

typedef struct {
  uint8_t icon_id;
  char label[FLIP_CUSTOM_LABEL_LEN];
} FlipCustomApp;

typedef struct {
  uint16_t version;
  uint8_t count;
  uint8_t pad;
  FlipCustomApp apps[FLIP_CUSTOM_APP_MAX];
} FlipCustomApps;

typedef struct {
  uint16_t version;
  uint8_t tile_order[FLIP_TOTAL_TILE_COUNT];
  uint32_t enabled_mask;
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
} FlipSettings;

void flip_settings_default(FlipSettings *settings);
void flip_settings_sanitize(FlipSettings *settings);
bool flip_settings_load(FlipSettings *settings);
bool flip_settings_save(const FlipSettings *settings);
bool flip_settings_splash_uses_white(const FlipSettings *settings);

void flip_custom_apps_default(FlipCustomApps *apps);
void flip_custom_apps_sanitize(FlipCustomApps *apps);
bool flip_custom_apps_load(FlipCustomApps *apps);
bool flip_custom_apps_save(const FlipCustomApps *apps);
