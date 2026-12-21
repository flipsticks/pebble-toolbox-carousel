#pragma once

#include <stdbool.h>
#include <stdint.h>

#define FLIP_POGO_MS 198
#define FLIP_PUNCH_MS 200
#define FLIP_RAIL_NUDGE_PX 5
#define FLIP_RAIL_RELEASE_MS 144
#define FLIP_LINGER_SNAP_MS 165
#define FLIP_RETURN_CAROUSEL_MS 200

// Selected content carries the button direction, then settles with one small recoil.
static inline int16_t flip_feedback_y(uint16_t elapsed, uint16_t duration, int8_t direction) {
  static const int16_t positions[] = {0, 6, 4, 1, -1, 0};
  if (!duration || elapsed >= duration) return 0;
  uint32_t phase = (uint32_t)elapsed * 5000 / duration;
  uint8_t i = phase / 1000;
  int16_t y = positions[i] + (positions[i + 1] - positions[i]) * (int32_t)(phase % 1000) / 1000;
  return y * (direction < 0 ? -1 : 1);
}

// A real row/card translation, with a restrained 6% landing overshoot.
static inline int16_t flip_settle_progress(uint16_t elapsed, uint16_t duration) {
  static const int16_t positions[] = {0, 620, 940, 1060, 1015, 1000};
  if (!duration || elapsed >= duration) return 1000;
  uint32_t phase = (uint32_t)elapsed * 5000 / duration;
  uint8_t i = phase / 1000;
  return positions[i] + (positions[i + 1] - positions[i]) * (int32_t)(phase % 1000) / 1000;
}

// PebbleOS ActionBarLayer press physics: -5 px left while held, 144 ms EaseOut return.
static inline int16_t flip_rail_nudge_x(bool held, uint16_t elapsed_ms) {
  if (held) return -FLIP_RAIL_NUDGE_PX;
  if (elapsed_ms >= FLIP_RAIL_RELEASE_MS) return 0;
  uint32_t rem = (uint32_t)(FLIP_RAIL_RELEASE_MS - elapsed_ms);
  uint32_t denom = (uint32_t)FLIP_RAIL_RELEASE_MS * FLIP_RAIL_RELEASE_MS * FLIP_RAIL_RELEASE_MS;
  return -(int16_t)((FLIP_RAIL_NUDGE_PX * rem * rem * rem + denom / 2u) / denom);
}

// Six 33 ms beats from the approved Pogo study. Fixed-point scale is 1000 = 1x.
typedef struct {
  int16_t old_icon_y, new_icon_y;
  int16_t old_name_y, new_name_y;
  int16_t scale_x, scale_y;
} FlipPogoFrame;

typedef struct {
  int16_t icon_x, name_x;
  int16_t scale_x, scale_y;
} FlipTugFrame;

static inline uint16_t flip_linger_tug_duration(uint16_t linger_ms) {
  uint16_t tug = (uint16_t)((uint32_t)linger_ms * 37u / 100u);
  if (tug < 220) tug = 220;
  if (tug > 650) tug = 650;
  if (tug > linger_ms / 2) tug = linger_ms / 2;
  return tug;
}

// Gradual elastic pull toward the left edge before snapping off-screen.
static inline FlipTugFrame flip_linger_tug_frame(uint16_t elapsed, uint16_t tug_ms) {
  FlipTugFrame frame = {0, 0, 1000, 1000};
  if (!tug_ms) return frame;
  uint32_t e = elapsed >= tug_ms ? tug_ms : elapsed;
  int32_t p = (int32_t)((uint64_t)e * e * 1000u / ((uint64_t)tug_ms * tug_ms));
  frame.icon_x = (int16_t)(-(22 * p / 1000));
  frame.name_x = (int16_t)(-(10 * p / 1000));
  frame.scale_x = (int16_t)(1000 + 240 * p / 1000);
  frame.scale_y = (int16_t)(1000 - 120 * p / 1000);
  return frame;
}

// Fast rubber-band snap exiting past the left edge of the display.
static inline FlipTugFrame flip_linger_snap_frame(uint16_t elapsed, int16_t width) {
  uint32_t e = elapsed >= FLIP_LINGER_SNAP_MS ? FLIP_LINGER_SNAP_MS : elapsed;
  int16_t target = (int16_t)(width + 48);
  int32_t t = (int32_t)(e * 1000u / FLIP_LINGER_SNAP_MS);
  int32_t inv_i = 1000 - t;
  int32_t ease_i = 1000 - inv_i * inv_i / 1000;
  int32_t t_name = e > 20 ? (int32_t)((e - 20) * 1000u / (FLIP_LINGER_SNAP_MS - 20)) : 0;
  int32_t inv_n = 1000 - t_name;
  int32_t ease_n = 1000 - inv_n * inv_n / 1000;
  int32_t sx;
  int32_t sy;
  if (t <= 350) {
    sx = 1240 + 140 * t / 350;
    sy = 880 - 100 * t / 350;
  } else {
    sx = 1380 - 240 * (t - 350) / 650;
    sy = 780 + 80 * (t - 350) / 650;
  }
  FlipTugFrame frame = {
    .icon_x = (int16_t)(-22 - (target - 22) * ease_i / 1000),
    .name_x = (int16_t)(-10 - (target - 10) * ease_n / 1000),
    .scale_x = (int16_t)sx,
    .scale_y = (int16_t)sy,
  };
  return frame;
}

// Simultaneous wipe shrinking the outgoing carousel left-to-right off screen with no dead pause.
static inline int16_t flip_linger_wipe_width(uint16_t elapsed, int16_t width) {
  if (elapsed == 0) return width;
  if (elapsed >= FLIP_LINGER_SNAP_MS) return 0;
  uint32_t rem = (uint32_t)(FLIP_LINGER_SNAP_MS - elapsed);
  uint32_t denom = (uint32_t)FLIP_LINGER_SNAP_MS * FLIP_LINGER_SNAP_MS * FLIP_LINGER_SNAP_MS;
  return (int16_t)((uint32_t)width * rem * rem * rem / denom);
}

// Reverse reveal width growing from 0 -> width left-to-right when returning to the carousel.
static inline int16_t flip_return_reveal_x(uint16_t elapsed, int16_t width) {
  if (elapsed == 0) return 0;
  if (elapsed >= FLIP_RETURN_CAROUSEL_MS) return width;
  uint32_t rem = (uint32_t)(FLIP_RETURN_CAROUSEL_MS - elapsed);
  uint32_t denom = (uint32_t)FLIP_RETURN_CAROUSEL_MS * FLIP_RETURN_CAROUSEL_MS * FLIP_RETURN_CAROUSEL_MS;
  return (int16_t)(width - (int16_t)((uint32_t)width * rem * rem * rem / denom));
}

// Reverse of tug+snap: icon and name enter from the left while relaxing from stretch.
static inline FlipTugFrame flip_return_carousel_frame(uint16_t elapsed, int16_t width) {
  FlipTugFrame frame = {0, 0, 1000, 1000};
  if (elapsed >= FLIP_RETURN_CAROUSEL_MS) return frame;
  uint32_t rem = (uint32_t)(FLIP_RETURN_CAROUSEL_MS - elapsed);
  int32_t inv3 = (int32_t)((rem * rem * rem) / 8000u);
  int16_t start_ix = (int16_t)-(width / 2 + 24);
  int16_t start_nx = (int16_t)-(width / 2 + 12);
  frame.icon_x = (int16_t)(start_ix * inv3 / 1000);
  frame.name_x = (int16_t)(start_nx * inv3 / 1000);
  frame.scale_x = (int16_t)(1000 + 240 * inv3 / 1000);
  frame.scale_y = (int16_t)(1000 - 120 * inv3 / 1000);
  return frame;
}

static inline int16_t flip_motion_sample(const int16_t values[7], uint16_t elapsed) {
  if (elapsed >= FLIP_POGO_MS) return values[6];
  uint16_t frame = elapsed / 33, fraction = elapsed % 33;
  return values[frame] + (values[frame + 1] - values[frame]) * fraction / 33;
}

static inline FlipPogoFrame flip_pogo_frame(uint16_t elapsed, int16_t height, int direction) {
  static const int16_t old_icon[] = {0, 5, -121, -214, -260, -267, -260};
  static const int16_t new_icon[] = {260, 260, 139, 46, 0, -7, 0};
  static const int16_t old_name[] = {0, 0, -120, -201, -243, -258, -260};
  static const int16_t new_name[] = {260, 260, 140, 59, 17, 2, 0};
  static const int16_t scale_x[] = {1000, 1139, 855, 834, 972, 1000, 1000};
  static const int16_t scale_y[] = {1000, 815, 1145, 1166, 1028, 1000, 1000};
  int16_t travel = height + 32;
  FlipPogoFrame frame = {
    .old_icon_y = flip_motion_sample(old_icon, elapsed) * travel / 260 * direction,
    .new_icon_y = flip_motion_sample(new_icon, elapsed) * travel / 260 * direction,
    .old_name_y = flip_motion_sample(old_name, elapsed) * travel / 260 * direction,
    .new_name_y = flip_motion_sample(new_name, elapsed) * travel / 260 * direction,
    .scale_x = flip_motion_sample(scale_x, elapsed),
    .scale_y = flip_motion_sample(scale_y, elapsed),
  };
  return frame;
}

static inline int16_t flip_punch_width(uint16_t elapsed, int16_t width) {
  if (elapsed <= 40) return width;
  if (elapsed >= FLIP_PUNCH_MS) return 0;
  uint32_t remaining = (uint32_t)(FLIP_PUNCH_MS - elapsed);
  return (int16_t)((uint32_t)width * remaining * remaining * remaining / (160u * 160u * 160u));
}

static inline int16_t flip_punch_nudge(uint16_t elapsed) {
  if (elapsed < 40) return 5 * elapsed / 40;
  return 5 + 8 * (1000 - flip_punch_width(elapsed, 1000)) / 1000;
}

// Pure-integer fixed-point easing (0..1000 -> 0..1000+) for carousel icon entry animations.
static inline int16_t flip_ease_out_cubic(uint16_t t) {
  if (t == 0) return 0;
  if (t >= 1000) return 1000;
  uint32_t r = (uint32_t)(1000 - t);
  uint32_t r3 = r * r / 1000u * r / 1000u;
  return (int16_t)(1000 - (int32_t)r3);
}

static inline int16_t flip_ease_out_back(uint16_t t) {
  if (t == 0) return 0;
  if (t >= 1000) return 1000;
  int64_t u = (int64_t)t - 1000;
  int64_t u2 = u * u;
  int64_t u3 = u2 * u;
  // c1 = 1.70158 -> 1702, c3 = 2.70158 -> 2702
  return (int16_t)(1000 + (2702LL * u3) / 1000000000LL + (1702LL * u2) / 1000000LL);
}

static inline uint16_t flip_tile_entry_duration(uint8_t tile) {
  static const uint16_t k_dur[12] = {
    340, 300, 330, 340, 300, 360, 360, 340, 360, 360, 340, 360
  };
  return tile < 12 ? k_dur[tile] : 340;
}

static inline uint16_t flip_motion_next_delay(uint16_t elapsed, uint16_t duration) {
  if (elapsed >= duration) return 0;
  uint16_t remaining = duration - elapsed;
  return remaining < 33 ? remaining : 33;
}
