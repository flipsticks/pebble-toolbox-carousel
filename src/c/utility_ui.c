#include "utility_ui.h"
#include <inttypes.h>
#include <string.h>

typedef struct { char letter; uint8_t width; uint8_t rows[7]; } Glyph;
static const Glyph s_letters[] = {
  {'0', 5, {31,27,27,27,27,27,31}},
  {'1', 5, {12,28,12,12,12,12,31}},
  {'2', 5, {31,3,3,31,24,24,31}},
  {'3', 5, {31,3,3,15,3,3,31}},
  {'4', 5, {27,27,27,31,3,3,3}},
  {'5', 5, {31,24,24,31,3,3,31}},
  {'6', 5, {31,24,24,31,27,27,31}},
  {'7', 5, {31,3,3,6,12,12,12}},
  {'8', 5, {31,27,27,31,27,27,31}},
  {'9', 5, {31,27,27,31,3,3,31}},
  {'A', 5, {14,17,17,31,17,17,17}},
  {'B', 5, {30,17,17,30,17,17,30}},
  {'C', 5, {15,16,16,16,16,16,15}},
  {'D', 5, {30,17,17,17,17,17,30}},
  {'E', 5, {31,16,16,30,16,16,31}},
  {'F', 5, {31,16,16,30,16,16,16}},
  {'G', 5, {15,16,16,23,17,17,15}},
  {'H', 5, {17,17,17,31,17,17,17}},
  {'I', 3, {7,2,2,2,2,2,7}},
  {'J', 5, {7,2,2,2,18,18,12}},
  {'K', 5, {17,18,20,24,20,18,17}},
  {'L', 5, {16,16,16,16,16,16,31}},
  {'M', 5, {17,27,21,21,17,17,17}},
  {'N', 5, {17,25,21,19,17,17,17}},
  {'O', 5, {14,17,17,17,17,17,14}},
  {'P', 5, {30,17,17,30,16,16,16}},
  {'Q', 5, {14,17,17,17,21,18,13}},
  {'R', 5, {30,17,17,30,20,18,17}},
  {'S', 5, {15,16,16,14,1,1,30}},
  {'T', 5, {31,4,4,4,4,4,4}},
  {'U', 5, {17,17,17,17,17,17,14}},
  {'V', 5, {17,17,17,17,17,10,4}},
  {'W', 5, {17,17,17,21,21,27,17}},
  {'X', 5, {17,17,10,4,10,17,17}},
  {'Y', 5, {17,17,10,4,4,4,4}},
  {'Z', 5, {31,1,2,4,8,16,31}},
  {':', 1, {0,1,1,0,1,1,0}},
  {'.', 1, {0,0,0,0,0,1,1}},
  {'-', 3, {0,0,0,7,0,0,0}},
  {'+', 3, {0,2,2,7,2,2,0}},
  {'/', 5, {1,2,2,4,8,8,16}},
  {'%', 5, {25,26,4,4,8,22,6}},
  {' ', 2, {0,0,0,0,0,0,0}},
  {'!', 1, {1,1,1,1,1,0,1}},
  {'<', 3, {1,2,4,2,1,0,0}},
  {'>', 3, {4,2,1,2,4,0,0}},
  {'=', 3, {0,7,0,7,0,0,0}},
  {'$', 5, {4,15,20,14,5,30,4}},
  {'&', 5, {12,18,20,8,21,18,13}},
  {',', 2, {0,0,0,0,0,1,2}},
};

// Unified 1-bit Aliased Lucide icon set (ISC licensed; see licenses/Lucide-LICENSE).
// Pre-trimmed to each icon's active ink bounding box for exact optical centering at 1x/2x scale.
typedef struct { uint8_t w; uint8_t h; uint16_t rows[16]; } IconGlyph;
static const IconGlyph s_icons[UI_NONE] = {
  /* UI_PLAY: 11x14 */
  {11, 14, {0x0600, 0x0780, 0x07c0, 0x07f0, 0x07f8, 0x07fe, 0x07ff, 0x07ff, 0x07fe, 0x07f8, 0x07f0, 0x07c0, 0x0780, 0x0600}},
  /* UI_PAUSE: 10x14 (two crisp 4x14 bars, 2px gap) */
  {10, 14, {0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf, 0x03cf}},
  /* UI_STOP: 12x12 solid square */
  {12, 12, {0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff, 0x0fff}},
  /* UI_NEXT: 13x12 skip-forward */
  {13, 12, {0x1c03, 0x1e03, 0x1f03, 0x1fc3, 0x1fe3, 0x1ff3, 0x1ff3, 0x1fe3, 0x1fc3, 0x1f03, 0x1e03, 0x1c03}},
  /* UI_UP: 12x6 */
  {12, 6, {0x0060, 0x00f0, 0x01f8, 0x039c, 0x070e, 0x0e07}},
  /* UI_DOWN: 12x6 */
  {12, 6, {0x0e07, 0x070e, 0x039c, 0x01f8, 0x00f0, 0x0060}},
  /* UI_PLUS: 12x12 */
  {12, 12, {0x0060, 0x0060, 0x0060, 0x0060, 0x0060, 0x0fff, 0x0fff, 0x0060, 0x0060, 0x0060, 0x0060, 0x0060}},
  /* UI_MINUS: 12x2 */
  {12, 2, {0x0fff, 0x0fff}},
  /* UI_RESET: 14x14 (rotate-ccw) */
  {14, 14, {0x33f0, 0x3ffc, 0x3c0e, 0x3e06, 0x3e03, 0x0003, 0x2003, 0x3003, 0x3003, 0x3003, 0x1806, 0x1c0e, 0x0ffc, 0x03f0}},
  /* UI_REFRESH: 14x14 (refresh-cw) */
  {14, 14, {0x03f1, 0x0fff, 0x1c0f, 0x180f, 0x301f, 0x3000, 0x3000, 0x0003, 0x0003, 0x3e03, 0x3c06, 0x3c0e, 0x3ffc, 0x23f0}},
  /* UI_CHECK: 14x10 */
  {14, 10, {0x0007, 0x000f, 0x001e, 0x003c, 0x3078, 0x38f0, 0x1de0, 0x0fc0, 0x0780, 0x0300}},
  /* UI_LOCK: 14x16 */
  {14, 16, {0x01e0, 0x03f0, 0x0738, 0x0618, 0x0618, 0x0618, 0x1ffe, 0x3fff, 0x3003, 0x3003, 0x30c3, 0x30c3, 0x3003, 0x3003, 0x3fff, 0x0ffc}},
  /* UI_UNLOCK: 14x16 */
  {14, 16, {0x01e0, 0x03f0, 0x0618, 0x0618, 0x0600, 0x0600, 0x1ffe, 0x3fff, 0x3003, 0x3003, 0x30c3, 0x30c3, 0x3003, 0x3003, 0x3fff, 0x0ffc}},
  /* UI_POWER: 14x15 */
  {14, 15, {0x00c0, 0x00c0, 0x00c0, 0x0ccc, 0x1cce, 0x38c7, 0x30c3, 0x30c3, 0x3003, 0x3003, 0x3007, 0x1806, 0x1c0e, 0x0ffc, 0x03f0}},
  /* UI_LAP: 13x16 */
  {13, 16, {0x0700, 0x1ff3, 0x187f, 0x180f, 0x1803, 0x1803, 0x1803, 0x1803, 0x1803, 0x1fc3, 0x1dff, 0x183e, 0x1800, 0x1800, 0x1800, 0x1000}},
  /* UI_REVIEW: 14x12 */
  {14, 12, {0x39ff, 0x39ff, 0x0000, 0x0000, 0x0000, 0x39ff, 0x39ff, 0x0000, 0x0000, 0x0000, 0x39ff, 0x39ff}},
  /* UI_DIE: 16x16 */
  {16, 16, {0x7ffe, 0xffff, 0xc003, 0xc003, 0xcc33, 0xcc33, 0xc003, 0xc183, 0xc183, 0xc003, 0xcc33, 0xcc33, 0xc003, 0xc003, 0xffff, 0x7ffe}},
  /* UI_BELL: 16x16 */
  {16, 16, {0x07e0, 0x0ff0, 0x1c38, 0x1818, 0x1818, 0x300c, 0x300c, 0x300c, 0x300c, 0x700e, 0xffff, 0xffff, 0x0000, 0x0660, 0x03c0, 0x0180}},
  /* UI_SUN: 16x16 */
  {16, 16, {0x0180, 0x0180, 0x318c, 0x381c, 0x13c8, 0x07e0, 0x0e70, 0xec37, 0xec37, 0x0e70, 0x07e0, 0x13c8, 0x381c, 0x318c, 0x0180, 0x0180}},
  /* UI_MOON: 14x14 */
  {14, 14, {0x0700, 0x0f00, 0x1f00, 0x1b00, 0x3300, 0x3300, 0x3180, 0x31c0, 0x30ff, 0x183f, 0x1c07, 0x0e0e, 0x07fc, 0x01f0}},
  /* UI_CLOCK: 14x14 */
  {14, 14, {0x07f8, 0x0e1c, 0x1806, 0x30c3, 0x30c3, 0x20c1, 0x20c1, 0x20f1, 0x2031, 0x3003, 0x3003, 0x1806, 0x0e1c, 0x07f8}},
};

static uint8_t s_glyph_lut[128];
static uint8_t s_space_glyph_idx;
static bool s_glyph_lut_ready;

static void init_glyph_lut(void) {
  s_space_glyph_idx = 0;
  for (unsigned i = 0; i < ARRAY_LENGTH(s_letters); ++i) {
    if (s_letters[i].letter == ' ') {
      s_space_glyph_idx = (uint8_t)i;
      break;
    }
  }
  memset(s_glyph_lut, s_space_glyph_idx, sizeof(s_glyph_lut));
  for (unsigned i = 0; i < ARRAY_LENGTH(s_letters); ++i) {
    unsigned char ch = (unsigned char)s_letters[i].letter;
    if (ch < 128) s_glyph_lut[ch] = (uint8_t)i;
  }
  s_glyph_lut_ready = true;
}

void ui_init(void) {
  init_glyph_lut();
}
void ui_deinit(void) {}
static bool s_clipping;
static GRect s_clip;
void ui_clip_set(GRect clip) { s_clipping = true; s_clip = clip; }
void ui_clip_clear(void) { s_clipping = false; }
void ui_fill_rect(GContext *ctx, GRect rect, GColor color, uint8_t radius) {
  if (s_clipping) grect_clip(&rect, &s_clip);
  if (rect.size.w <= 0 || rect.size.h <= 0) return;
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, rect, radius, radius ? GCornersAll : GCornerNone);
}
static const Glyph *glyph(char ch) {
  if (!s_glyph_lut_ready) init_glyph_lut();
  if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
  unsigned char u = (unsigned char)ch;
  return &s_letters[u < 128 ? s_glyph_lut[u] : s_space_glyph_idx];
}
static void draw_row_spans(GContext *ctx, uint16_t bits, uint8_t width,
                           int16_t x, int16_t y, uint8_t scale) {
  if (!bits) return;
  uint8_t col = 0;
  while (col < width) {
    if (!(bits & (uint16_t)(1u << (width - col - 1)))) {
      ++col;
      continue;
    }
    uint8_t start = col;
    while (col < width && (bits & (uint16_t)(1u << (width - col - 1)))) ++col;
    GRect span = GRect(x + start * scale, y, (col - start) * scale, scale);
    if (s_clipping) grect_clip(&span, &s_clip);
    if (span.size.w > 0 && span.size.h > 0)
      graphics_fill_rect(ctx, span, 0, GCornerNone);
  }
}
static void bitmap(GContext *ctx, const Glyph *g, int16_t x, int16_t y, uint8_t size) {
  for (uint8_t row = 0; row < 7; ++row)
    draw_row_spans(ctx, g->rows[row], g->width, x, (int16_t)(y + row * size), size);
}
static void icon_bitmap(GContext *ctx, const IconGlyph *g, int16_t x, int16_t y, uint8_t scale) {
  for (uint8_t row = 0; row < g->h; ++row)
    draw_row_spans(ctx, g->rows[row], g->w, x, (int16_t)(y + row * scale), scale);
}
void ui_text_align(GContext *ctx, const char *text, int16_t x, int16_t y,
                   uint8_t size, GColor color, int16_t max_width, int8_t align) {
  if (!text || !*text || size == 0) return;
  int16_t width = -1;
  for (const char *p = text; *p; ++p) width += glyph(*p)->width + 1;
  if (width <= 0) return;
  while (size > 1 && width * size > max_width) --size;
  int16_t start = align < 0 ? x : align > 0 ? x - width * size : x - width * size / 2;
  graphics_context_set_fill_color(ctx, color);
  for (const char *p = text; *p; ++p) {
    const Glyph *g = glyph(*p);
    bitmap(ctx, g, start, y, size);
    start += (g->width + 1) * size;
  }
}
void ui_text(GContext *ctx, const char *text, int16_t x, int16_t y,
             uint8_t size, GColor color, int16_t max_width) {
  ui_text_align(ctx, text, x, y, size, color, max_width, 0);
}
#if defined(PBL_ROUND)
void ui_text_curved(GContext *ctx, const char *text, GPoint center, int16_t radius,
                    int16_t center_deg, uint8_t size, GColor color, bool bottom) {
  if (!text || !*text || size == 0 || radius <= 0) return;
  int32_t total_px = 0;
  int16_t gap_x2 = (int16_t)((bottom ? 4 : 3) * size);
  for (const char *p = text; *p; ++p) {
    total_px += (int32_t)glyph(*p)->width * size * 2 + gap_x2;
  }
  total_px -= gap_x2;
  if (total_px <= 0) return;

  // TRIG_MAX_ANGLE / (2*pi) ~= 10430 (5215 in half-pixel units)
  int32_t total_ang = total_px * 5215 / radius;
  int32_t cur_ang = DEG_TO_TRIGANGLE(center_deg) + (bottom ? total_ang / 2 : -total_ang / 2);

  graphics_context_set_fill_color(ctx, color);
  int16_t dot = (int16_t)size;
  int16_t half_dot = dot / 2;

  for (const char *p = text; *p; ++p) {
    const Glyph *g = glyph(*p);
    int32_t ch_ang = (int32_t)g->width * size * 10430 / radius;
    int32_t mid_ang = bottom ? (cur_ang - ch_ang / 2) : (cur_ang + ch_ang / 2);
    int32_t sa = sin_lookup(mid_ang);
    int32_t ca = cos_lookup(mid_ang);
    int32_t tx = bottom ? -ca : ca;
    int32_t ty = bottom ? -sa : sa;
    int32_t dx_v = bottom ? sa : -sa;
    int32_t dy_v = bottom ? -ca : ca;
    int16_t cx0 = (int16_t)(center.x + (int32_t)radius * sa / TRIG_MAX_RATIO);
    int16_t cy0 = (int16_t)(center.y - (int32_t)radius * ca / TRIG_MAX_RATIO);
    int16_t gw_m1 = (int16_t)(g->width - 1);

    for (uint8_t row = 0; row < 7; ++row) {
      uint8_t bits = g->rows[row];
      if (!bits) continue;
      int32_t v_x2 = ((int32_t)row * 2 - 6) * size;
      for (uint8_t col = 0; col < g->width; ++col) {
        if (!(bits & (1u << (g->width - col - 1)))) continue;
        int32_t u_x2 = ((int32_t)col * 2 - gw_m1) * size;
        int16_t px = (int16_t)(cx0 + (u_x2 * tx + v_x2 * dx_v) / (TRIG_MAX_RATIO * 2));
        int16_t py = (int16_t)(cy0 + (u_x2 * ty + v_x2 * dy_v) / (TRIG_MAX_RATIO * 2));
        GRect drect = GRect(px - half_dot, py - half_dot, dot, dot);
        if (s_clipping) grect_clip(&drect, &s_clip);
        if (drect.size.w > 0 && drect.size.h > 0)
          graphics_fill_rect(ctx, drect, 0, GCornerNone);
      }
    }
    int32_t step_ang = ((int32_t)g->width * size * 2 + gap_x2) * 5215 / radius;
    cur_ang += bottom ? -step_ang : step_ang;
  }
}
#endif
void ui_icon(GContext *ctx, UiIcon icon, GPoint center, uint8_t size, GColor color) {
  if ((unsigned)icon >= UI_NONE || size == 0) return;
  const IconGlyph *g = &s_icons[icon];
  uint8_t scale = size / 16;
  if (!scale) scale = 1;
  int16_t ox = center.x - (int16_t)(g->w * scale) / 2;
  int16_t oy = center.y - (int16_t)(g->h * scale) / 2;
  graphics_context_set_fill_color(ctx, color);
  icon_bitmap(ctx, g, ox, oy, scale);
}
void ui_time(char *buffer, size_t length, int64_t milliseconds, bool centiseconds) {
  if (!buffer || length == 0) return;
  if (milliseconds < 0) milliseconds = 0;
  // Reduce durations > 49 days in whole-day chunks so Cortex-M4 uses fast 32-bit udiv.
  uint32_t extra_sec = 0;
  while (milliseconds > 4294967295LL) {
    milliseconds -= 86400000LL;
    extra_sec += 86400u;
  }
  uint32_t ms32 = (uint32_t)milliseconds;
  uint32_t seconds = extra_sec + ms32 / 1000u;
  uint32_t mins = seconds / 60u;
  unsigned secs = (unsigned)(seconds % 60u);
  if (centiseconds) {
    unsigned cs = (unsigned)((ms32 % 1000u) / 10u);
    snprintf(buffer, length, "%02lu:%02u.%02u", (unsigned long)mins, secs, cs);
  } else {
    snprintf(buffer, length, "%02lu:%02u", (unsigned long)mins, secs);
  }
}
