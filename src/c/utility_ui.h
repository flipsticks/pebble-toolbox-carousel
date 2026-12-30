#pragma once
#include <pebble.h>

typedef enum {
  UI_PLAY, UI_PAUSE, UI_STOP, UI_NEXT,
  UI_UP, UI_DOWN, UI_PLUS, UI_MINUS,
  UI_RESET, UI_REFRESH, UI_CHECK, UI_LOCK, UI_UNLOCK,
  UI_POWER, UI_LAP, UI_REVIEW, UI_DIE, UI_BELL,
  UI_SUN, UI_MOON, UI_CLOCK, UI_NONE
} UiIcon;

// Integer-sized 5×7 lettering keeps the approved concepts crisp at native resolution.
void ui_text(GContext *ctx, const char *text, int16_t x, int16_t y,
             uint8_t size, GColor color, int16_t max_width);
void ui_text_align(GContext *ctx, const char *text, int16_t x, int16_t y,
                   uint8_t size, GColor color, int16_t max_width, int8_t align);
#if defined(PBL_ROUND)
void ui_text_curved(GContext *ctx, const char *text, GPoint center, int16_t radius,
                    int16_t center_deg, uint8_t size, GColor color, bool bottom);
#endif
void ui_icon(GContext *ctx, UiIcon icon, GPoint center, uint8_t size, GColor color);
void ui_time(char *buffer, size_t length, int64_t milliseconds, bool centiseconds);

void ui_clip_set(GRect clip);
void ui_clip_clear(void);
void ui_fill_rect(GContext *ctx, GRect rect, GColor color, uint8_t radius);

void ui_init(void);
void ui_deinit(void);
