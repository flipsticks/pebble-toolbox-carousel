#pragma once

#include <stdbool.h>
#include <stdint.h>

static inline int flip_determine_forward_button(int launch_reason, int quick_launch_reason,
                                                bool launch_button_available, int launch_button,
                                                int up_button, int down_button) {
  if (launch_reason == quick_launch_reason && launch_button_available &&
      (launch_button == up_button || launch_button == down_button)) {
    return launch_button;
  }
  return down_button;
}

// Launch hop matches physical button scrolling: Up slides down from top (-1), Down slides up from bottom (+1).
static inline int8_t flip_launch_motion_direction(int forward_button, int up_button) {
  return forward_button == up_button ? -1 : 1;
}

static inline bool flip_should_route_wakeup(int launch_reason, int wakeup_launch_reason,
                                            bool event_valid, int32_t cookie,
                                            int32_t expected_cookie, int timer_state,
                                            int expired_state) {
  return launch_reason == wakeup_launch_reason && event_valid && cookie == expected_cookie &&
         timer_state == expired_state;
}

typedef enum {
  FLIP_BACK_ACT_EXIT = 0,
  FLIP_BACK_ACT_CAROUSEL = 1,
  FLIP_BACK_ACT_STEP_INTERNAL = 2,
} FlipBackAction;

static inline FlipBackAction flip_resolve_back_action(uint8_t back_mode, bool on_preview,
                                                      bool has_internal_step) {
  if (on_preview || back_mode == 0 || back_mode > 2) return FLIP_BACK_ACT_EXIT;
  if (back_mode == 2 && has_internal_step) return FLIP_BACK_ACT_STEP_INTERNAL;
  return FLIP_BACK_ACT_CAROUSEL;
}
