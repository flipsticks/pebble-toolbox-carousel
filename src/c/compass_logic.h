#pragma once

#include <stdint.h>

static inline int compass_clockwise_degrees(int32_t magnetic_heading, int32_t trig_max_angle) {
  if (trig_max_angle <= 0) return 0;
  int32_t cw = (trig_max_angle - (magnetic_heading % trig_max_angle)) % trig_max_angle;
  if (cw < 0) cw += trig_max_angle;
  uint32_t umax = (uint32_t)trig_max_angle;
  uint32_t deg = ((uint32_t)cw * 360u + umax / 2u) / umax;
  return (int)(deg % 360u);
}

static inline const char *compass_cardinal_label(int degrees) {
  static const char *const labels[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int norm = degrees % 360;
  if (norm < 0) norm += 360;
  return labels[((norm + 22) % 360) / 45];
}

// Screen angle clockwise from 12 o'clock where a locked bearing marker sits on the bezel.
static inline int32_t compass_locked_screen_angle(int32_t magnetic_heading,
                                                  int32_t locked_clockwise_trig,
                                                  int32_t trig_max_angle) {
  if (trig_max_angle <= 0) return 0;
  int32_t angle = (magnetic_heading + locked_clockwise_trig) % trig_max_angle;
  return angle < 0 ? angle + trig_max_angle : angle;
}
