#include "settings.h"

#include <string.h>

#define SETTINGS_SCHEMA_VERSION 8
#define SETTINGS_PERSIST_KEY 300
#define CUSTOM_APPS_SCHEMA_VERSION 1
#define CUSTOM_APPS_PERSIST_KEY 301
#define LEGACY_V12_TILE_COUNT 3
#define LEGACY_V3_TILE_COUNT 7
#define LEGACY_V45_TILE_COUNT 10
#define LEGACY_V6_TILE_COUNT 9
#define LEGACY_V7_TILE_COUNT 12
#define NEW_V7_BITS_MASK 0x0E00u

// Legacy v1-v6 records are kept explicit so upgrades preserve every existing preference.
typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V12_TILE_COUNT];
  uint8_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
} FlipSettingsV1;

typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V12_TILE_COUNT];
  uint8_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
  uint32_t splash_color;
} FlipSettingsV2;

typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V3_TILE_COUNT];
  uint8_t enabled_mask;
  uint16_t linger_ms;
  uint8_t quick_minutes[3];
  uint8_t vibration;
  uint32_t splash_color;
  uint8_t pomo_work_min;
  uint8_t pomo_break_min;
  uint8_t pomo_long_break_min;
  uint8_t pomo_rounds;
} FlipSettingsV3;

typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V45_TILE_COUNT];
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
} FlipSettingsV4;

typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V45_TILE_COUNT];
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
} FlipSettingsV5;

typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V6_TILE_COUNT];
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
} FlipSettingsV6;

typedef struct {
  uint16_t version;
  uint8_t tile_order[LEGACY_V7_TILE_COUNT];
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
} FlipSettingsV7;

static const char *const k_default_wc_labels[FLIP_WC_CITY_COUNT] = {
  "LONDON", "SYDNEY", "NEW YORK"
};
static const int16_t k_default_wc_offsets[FLIP_WC_CITY_COUNT] = {0, 660, -300};

bool flip_settings_splash_uses_white(const FlipSettings *settings) {
  // Linear sRGB luminance at Pebble's four channel levels, scaled by 100000.
  static const uint32_t linear[] = {0, 9084, 40198, 100000};
  uint32_t rgb = settings->splash_color;
  uint32_t luminance = 2126 * linear[((rgb >> 16) & 255) / 85] +
                       7152 * linear[((rgb >> 8) & 255) / 85] +
                        722 * linear[(rgb & 255) / 85];
  return luminance <= 179130000;
}

void flip_settings_default(FlipSettings *settings) {
  memset(settings, 0, sizeof(*settings));
  settings->version = SETTINGS_SCHEMA_VERSION;
  for (uint8_t i = 0; i < FLIP_TOTAL_TILE_COUNT; ++i) settings->tile_order[i] = i;
  settings->enabled_mask = FLIP_TILE_ALL_MASK;
  settings->linger_ms = 1500;
  settings->quick_minutes[0] = 5;
  settings->quick_minutes[1] = 10;
  settings->quick_minutes[2] = 15;
  settings->vibration = FLIP_VIBE_SYSTEM;
  settings->pomo_work_min = 25;
  settings->pomo_break_min = 5;
  settings->pomo_long_break_min = 15;
  settings->pomo_rounds = 4;
  settings->speaker_chime = 1;
  settings->speaker_volume = 80;
  settings->touch_enabled = 1;
  settings->metro_bpm = 120;
  settings->metro_mode = 0;
  settings->back_mode = FLIP_BACK_WATCHFACE;
  settings->interval_work_sec = 30;
  settings->interval_rest_sec = 15;
  settings->interval_rounds = 6;
  settings->tip_default_pct = 15;
  for (uint8_t i = 0; i < FLIP_WC_CITY_COUNT; ++i) {
    settings->wc_offset_min[i] = k_default_wc_offsets[i];
    snprintf(settings->wc_label[i], FLIP_WC_LABEL_LEN, "%s", k_default_wc_labels[i]);
  }
}

static void sanitize_wc_label(char out[FLIP_WC_LABEL_LEN], const char *fallback) {
  out[FLIP_WC_LABEL_LEN - 1] = '\0';
  uint8_t w = 0;
  for (uint8_t r = 0; r < FLIP_WC_LABEL_LEN - 1 && out[r]; ++r) {
    unsigned char ch = (unsigned char)out[r];
    if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - ('a' - 'A'));
    if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' || ch == '.') {
      if (w == 0 && ch == ' ') continue;
      out[w++] = (char)ch;
    }
  }
  while (w > 0 && out[w - 1] == ' ') --w;
  out[w] = '\0';
  if (w == 0) snprintf(out, FLIP_WC_LABEL_LEN, "%s", fallback);
}

void flip_settings_sanitize(FlipSettings *settings) {
  uint8_t clean_order[FLIP_TOTAL_TILE_COUNT];
  uint32_t used = 0;
  uint8_t write = 0;
  for (uint8_t i = 0; i < FLIP_TOTAL_TILE_COUNT; ++i) {
    uint8_t tile = settings->tile_order[i];
    if (tile < FLIP_TOTAL_TILE_COUNT && !(used & (1u << tile))) {
      clean_order[write++] = tile;
      used |= (1u << tile);
    }
  }
  for (uint8_t tile = 0; tile < FLIP_TOTAL_TILE_COUNT; ++tile) {
    if (!(used & (1u << tile))) clean_order[write++] = tile;
  }
  memcpy(settings->tile_order, clean_order, sizeof(clean_order));
  settings->enabled_mask &= FLIP_TOTAL_TILE_MASK;
  if (!settings->enabled_mask) settings->enabled_mask = 0x0001u;
  if (settings->linger_ms < 500) settings->linger_ms = 500;
  if (settings->linger_ms > 5000) settings->linger_ms = 5000;
  for (uint8_t i = 0; i < 3; ++i) {
    if (settings->quick_minutes[i] < 1) settings->quick_minutes[i] = 1;
    if (settings->quick_minutes[i] > 60) settings->quick_minutes[i] = 60;
  }
  if (settings->vibration > FLIP_VIBE_NONE) settings->vibration = FLIP_VIBE_SYSTEM;
  if (settings->splash_color > 0xFFFFFF) settings->splash_color = 0; // Ink
  uint32_t rgb = settings->splash_color;
  settings->splash_color = 0;
  for (uint8_t shift = 0; shift <= 16; shift += 8) {
    uint32_t channel = ((rgb >> shift) & 255);
    settings->splash_color |= ((channel + 42) / 85 * 85) << shift;
  }
  if (settings->pomo_work_min < 5) settings->pomo_work_min = 5;
  if (settings->pomo_work_min > 90) settings->pomo_work_min = 90;
  if (settings->pomo_break_min < 1) settings->pomo_break_min = 1;
  if (settings->pomo_break_min > 30) settings->pomo_break_min = 30;
  if (settings->pomo_long_break_min < 5) settings->pomo_long_break_min = 5;
  if (settings->pomo_long_break_min > 60) settings->pomo_long_break_min = 60;
  if (settings->pomo_rounds < 2) settings->pomo_rounds = 2;
  if (settings->pomo_rounds > 8) settings->pomo_rounds = 8;
  settings->speaker_chime = settings->speaker_chime ? 1 : 0;
  if (settings->speaker_volume < 10) settings->speaker_volume = 10;
  if (settings->speaker_volume > 100) settings->speaker_volume = 100;
  settings->touch_enabled = settings->touch_enabled ? 1 : 0;
  if (settings->metro_bpm < 30) settings->metro_bpm = 30;
  if (settings->metro_bpm > 240) settings->metro_bpm = 240;
  if (settings->metro_mode > 2) settings->metro_mode = 0;
  if (settings->back_mode > FLIP_BACK_STEP) settings->back_mode = FLIP_BACK_WATCHFACE;
  if (settings->interval_work_sec < 5) settings->interval_work_sec = 5;
  if (settings->interval_work_sec > 300) settings->interval_work_sec = 300;
  if (settings->interval_rest_sec < 5) settings->interval_rest_sec = 5;
  if (settings->interval_rest_sec > 180) settings->interval_rest_sec = 180;
  if (settings->interval_rounds < 2) settings->interval_rounds = 2;
  if (settings->interval_rounds > 20) settings->interval_rounds = 20;
  if (settings->tip_default_pct > 30) settings->tip_default_pct = 30;
  for (uint8_t i = 0; i < FLIP_WC_CITY_COUNT; ++i) {
    if (settings->wc_offset_min[i] < -720) settings->wc_offset_min[i] = -720;
    if (settings->wc_offset_min[i] > 840) settings->wc_offset_min[i] = 840;
    sanitize_wc_label(settings->wc_label[i], k_default_wc_labels[i]);
  }
  settings->version = SETTINGS_SCHEMA_VERSION;
}

static void migrate_legacy_tiles(FlipSettings *settings, const uint8_t *old_order,
                                 uint8_t old_count, uint8_t old_mask) {
  uint16_t old_valid_mask = (uint16_t)((1u << old_count) - 1u);
  uint16_t new_bits_mask = (uint16_t)(FLIP_TILE_ALL_MASK & ~old_valid_mask);
  memcpy(settings->tile_order, old_order, old_count);
  for (uint8_t i = old_count; i < FLIP_TOTAL_TILE_COUNT; ++i) {
    settings->tile_order[i] = i;
  }
  // Enable newly added utilities on upgrade while preserving existing visibility choices.
  settings->enabled_mask = (uint32_t)((old_mask & old_valid_mask) | new_bits_mask);
}

static void migrate_v456_tiles(FlipSettings *settings, const uint8_t *old_order,
                               uint8_t old_count, uint16_t old_mask) {
  uint8_t write = 0;
  for (uint8_t i = 0; i < old_count && write < LEGACY_V6_TILE_COUNT; ++i) {
    // Old tile 9 (Deck) is removed; preserve relative order of tiles 0..8.
    if (old_order[i] < LEGACY_V6_TILE_COUNT) {
      settings->tile_order[write++] = old_order[i];
    }
  }
  for (uint8_t t = 0; t < LEGACY_V6_TILE_COUNT && write < LEGACY_V6_TILE_COUNT; ++t) {
    settings->tile_order[write++] = t;
  }
  for (uint8_t t = LEGACY_V6_TILE_COUNT; t < FLIP_TOTAL_TILE_COUNT; ++t) {
    settings->tile_order[t] = t;
  }
  settings->enabled_mask = (uint32_t)((old_mask & 0x01FFu) | NEW_V7_BITS_MASK);
}

bool flip_settings_load(FlipSettings *settings) {
  flip_settings_default(settings);
  int size = persist_get_size(SETTINGS_PERSIST_KEY);
  if (size == (int)sizeof(FlipSettingsV1)) {
    FlipSettingsV1 old;
    if (persist_read_data(SETTINGS_PERSIST_KEY, &old, sizeof(old)) != size || old.version != 1)
      return false;
    migrate_legacy_tiles(settings, old.tile_order, LEGACY_V12_TILE_COUNT, old.enabled_mask);
    settings->linger_ms = old.linger_ms;
    memcpy(settings->quick_minutes, old.quick_minutes, sizeof(old.quick_minutes));
    settings->vibration = old.vibration;
    flip_settings_sanitize(settings);
    flip_settings_save(settings);
    return true;
  }
  if (size == (int)sizeof(FlipSettingsV2)) {
    FlipSettingsV2 old;
    if (persist_read_data(SETTINGS_PERSIST_KEY, &old, sizeof(old)) != size || old.version != 2)
      return false;
    migrate_legacy_tiles(settings, old.tile_order, LEGACY_V12_TILE_COUNT, old.enabled_mask);
    settings->linger_ms = old.linger_ms;
    memcpy(settings->quick_minutes, old.quick_minutes, sizeof(old.quick_minutes));
    settings->vibration = old.vibration;
    settings->splash_color = old.splash_color;
    flip_settings_sanitize(settings);
    flip_settings_save(settings);
    return true;
  }
  if (size == (int)sizeof(FlipSettingsV3)) {
    FlipSettingsV3 old;
    if (persist_read_data(SETTINGS_PERSIST_KEY, &old, sizeof(old)) != size || old.version != 3)
      return false;
    migrate_legacy_tiles(settings, old.tile_order, LEGACY_V3_TILE_COUNT, old.enabled_mask);
    settings->linger_ms = old.linger_ms;
    memcpy(settings->quick_minutes, old.quick_minutes, sizeof(old.quick_minutes));
    settings->vibration = old.vibration;
    settings->splash_color = old.splash_color;
    settings->pomo_work_min = old.pomo_work_min;
    settings->pomo_break_min = old.pomo_break_min;
    settings->pomo_long_break_min = old.pomo_long_break_min;
    settings->pomo_rounds = old.pomo_rounds;
    flip_settings_sanitize(settings);
    flip_settings_save(settings);
    return true;
  }
  if (size == (int)sizeof(FlipSettingsV4) || size == (int)sizeof(FlipSettingsV5) ||
      size == (int)sizeof(FlipSettingsV6)) {
    // v4, v5, and v6 all share 36 B due to alignment/tail padding; dispatch on version.
    uint8_t buf[sizeof(FlipSettingsV5)];
    if (persist_read_data(SETTINGS_PERSIST_KEY, buf, (size_t)size) != size) return false;
    uint16_t ver = 0;
    memcpy(&ver, buf, sizeof(ver));
    if (ver == 4 || ver == 5) {
      FlipSettingsV5 old;
      memcpy(&old, buf, sizeof(old));
      migrate_v456_tiles(settings, old.tile_order, LEGACY_V45_TILE_COUNT, old.enabled_mask);
      settings->linger_ms = old.linger_ms;
      memcpy(settings->quick_minutes, old.quick_minutes, sizeof(old.quick_minutes));
      settings->vibration = old.vibration;
      settings->splash_color = old.splash_color;
      settings->pomo_work_min = old.pomo_work_min;
      settings->pomo_break_min = old.pomo_break_min;
      settings->pomo_long_break_min = old.pomo_long_break_min;
      settings->pomo_rounds = old.pomo_rounds;
      settings->speaker_chime = old.speaker_chime;
      settings->speaker_volume = old.speaker_volume;
      settings->touch_enabled = old.touch_enabled;
      settings->metro_bpm = old.metro_bpm;
      settings->metro_mode = old.metro_mode;
      settings->back_mode = ver == 5 ? old.back_mode : FLIP_BACK_WATCHFACE;
      flip_settings_sanitize(settings);
      flip_settings_save(settings);
      return true;
    }
    if (ver == 6) {
      FlipSettingsV6 old;
      memcpy(&old, buf, sizeof(old));
      migrate_v456_tiles(settings, old.tile_order, LEGACY_V6_TILE_COUNT, old.enabled_mask);
      settings->linger_ms = old.linger_ms;
      memcpy(settings->quick_minutes, old.quick_minutes, sizeof(old.quick_minutes));
      settings->vibration = old.vibration;
      settings->splash_color = old.splash_color;
      settings->pomo_work_min = old.pomo_work_min;
      settings->pomo_break_min = old.pomo_break_min;
      settings->pomo_long_break_min = old.pomo_long_break_min;
      settings->pomo_rounds = old.pomo_rounds;
      settings->speaker_chime = old.speaker_chime;
      settings->speaker_volume = old.speaker_volume;
      settings->touch_enabled = old.touch_enabled;
      settings->metro_bpm = old.metro_bpm;
      settings->metro_mode = old.metro_mode;
      settings->back_mode = old.back_mode;
      flip_settings_sanitize(settings);
      flip_settings_save(settings);
      return true;
    }
    return false;
  }
  if (size == (int)sizeof(FlipSettingsV7)) {
    FlipSettingsV7 old;
    if (persist_read_data(SETTINGS_PERSIST_KEY, &old, sizeof(old)) != size || old.version != 7)
      return false;
    memcpy(settings->tile_order, old.tile_order, LEGACY_V7_TILE_COUNT);
    for (uint8_t t = LEGACY_V7_TILE_COUNT; t < FLIP_TOTAL_TILE_COUNT; ++t) {
      settings->tile_order[t] = t;
    }
    settings->enabled_mask = (uint32_t)(old.enabled_mask & FLIP_TILE_ALL_MASK);
    settings->linger_ms = old.linger_ms;
    memcpy(settings->quick_minutes, old.quick_minutes, sizeof(old.quick_minutes));
    settings->vibration = old.vibration;
    settings->splash_color = old.splash_color;
    settings->pomo_work_min = old.pomo_work_min;
    settings->pomo_break_min = old.pomo_break_min;
    settings->pomo_long_break_min = old.pomo_long_break_min;
    settings->pomo_rounds = old.pomo_rounds;
    settings->speaker_chime = old.speaker_chime;
    settings->speaker_volume = old.speaker_volume;
    settings->touch_enabled = old.touch_enabled;
    settings->metro_bpm = old.metro_bpm;
    settings->metro_mode = old.metro_mode;
    settings->back_mode = old.back_mode;
    settings->interval_work_sec = old.interval_work_sec;
    settings->interval_rest_sec = old.interval_rest_sec;
    settings->interval_rounds = old.interval_rounds;
    settings->tip_default_pct = old.tip_default_pct;
    memcpy(settings->wc_offset_min, old.wc_offset_min, sizeof(old.wc_offset_min));
    memcpy(settings->wc_label, old.wc_label, sizeof(old.wc_label));
    flip_settings_sanitize(settings);
    flip_settings_save(settings);
    return true;
  }
  if (size != (int)sizeof(*settings)) return false;
  FlipSettings stored;
  if (persist_read_data(SETTINGS_PERSIST_KEY, &stored, sizeof(stored)) != size) return false;
  if (stored.version != SETTINGS_SCHEMA_VERSION) return false;
  *settings = stored;
  flip_settings_sanitize(settings);
  return true;
}

bool flip_settings_save(const FlipSettings *settings) {
  return persist_write_data(SETTINGS_PERSIST_KEY, settings, sizeof(*settings)) ==
         (int)sizeof(*settings);
}

static void sanitize_custom_label(char out[FLIP_CUSTOM_LABEL_LEN]) {
  out[FLIP_CUSTOM_LABEL_LEN - 1] = '\0';
  uint8_t w = 0;
  for (uint8_t r = 0; r < FLIP_CUSTOM_LABEL_LEN - 1 && out[r]; ++r) {
    unsigned char ch = (unsigned char)out[r];
    if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - ('a' - 'A'));
    if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
        ch == ' ' || ch == '-' || ch == '.' || ch == '+') {
      if (w == 0 && ch == ' ') continue;
      out[w++] = (char)ch;
    }
  }
  while (w > 0 && out[w - 1] == ' ') --w;
  out[w] = '\0';
  if (w == 0) snprintf(out, FLIP_CUSTOM_LABEL_LEN, "APP");
}

void flip_custom_apps_default(FlipCustomApps *apps) {
  memset(apps, 0, sizeof(*apps));
  apps->version = CUSTOM_APPS_SCHEMA_VERSION;
}

void flip_custom_apps_sanitize(FlipCustomApps *apps) {
  if (apps->count > FLIP_CUSTOM_APP_MAX) apps->count = FLIP_CUSTOM_APP_MAX;
  for (uint8_t i = 0; i < apps->count; ++i) {
    if (apps->apps[i].icon_id >= FLIP_CUSTOM_ICON_COUNT) apps->apps[i].icon_id = 0;
    sanitize_custom_label(apps->apps[i].label);
  }
  for (uint8_t i = apps->count; i < FLIP_CUSTOM_APP_MAX; ++i) {
    apps->apps[i].icon_id = 0;
    apps->apps[i].label[0] = '\0';
  }
  apps->version = CUSTOM_APPS_SCHEMA_VERSION;
}

bool flip_custom_apps_load(FlipCustomApps *apps) {
  flip_custom_apps_default(apps);
  int size = persist_get_size(CUSTOM_APPS_PERSIST_KEY);
  if (size != (int)sizeof(*apps)) return false;
  FlipCustomApps stored;
  if (persist_read_data(CUSTOM_APPS_PERSIST_KEY, &stored, sizeof(stored)) != size) return false;
  if (stored.version != CUSTOM_APPS_SCHEMA_VERSION) return false;
  *apps = stored;
  flip_custom_apps_sanitize(apps);
  return true;
}

bool flip_custom_apps_save(const FlipCustomApps *apps) {
  return persist_write_data(CUSTOM_APPS_PERSIST_KEY, apps, sizeof(*apps)) ==
         (int)sizeof(*apps);
}
