#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/logic.h"

#define MAX_LAPS 99
#define LAPS_PER_CHUNK 56

static void append_lap(uint32_t laps[MAX_LAPS], uint8_t *count, uint32_t value) {
  if (*count == MAX_LAPS) {
    memmove(&laps[0], &laps[1], sizeof(laps[0]) * (MAX_LAPS - 1));
    --*count;
  }
  laps[(*count)++] = value;
}

static int64_t elapsed(int running, int64_t accumulated, int64_t started, int64_t now) {
  int64_t delta = now - started;
  return accumulated + (running && delta > 0 ? delta : 0);
}

int main(void) {
  assert(flip_determine_forward_button(5, 5, true, 1, 1, 3) == 1);
  assert(flip_determine_forward_button(5, 5, true, 3, 1, 3) == 3);
  assert(flip_determine_forward_button(5, 5, true, 2, 1, 3) == 3);
  assert(flip_determine_forward_button(1, 5, true, 1, 1, 3) == 3);
  assert(flip_determine_forward_button(5, 5, false, 1, 1, 3) == 3);
  assert(flip_launch_motion_direction(1, 1) == -1);
  assert(flip_launch_motion_direction(3, 1) == 1);

  assert(flip_should_route_wakeup(3, 3, true, 42, 42, 3, 3));
  assert(!flip_should_route_wakeup(2, 3, true, 42, 42, 3, 3));
  assert(!flip_should_route_wakeup(3, 3, false, 42, 42, 3, 3));
  assert(!flip_should_route_wakeup(3, 3, true, 7, 42, 3, 3));
  assert(!flip_should_route_wakeup(3, 3, true, 42, 42, 1, 3));

  uint32_t laps[MAX_LAPS] = {0};
  uint8_t count = 0;
  for (int i = 1; i <= 100; ++i) append_lap(laps, &count, (uint32_t)(i * 10));
  assert(count == 99);
  assert(laps[0] == 20);
  assert(laps[98] == 1000);
  assert((count + LAPS_PER_CHUNK - 1) / LAPS_PER_CHUNK == 2);

  assert(elapsed(1, 1500, 10000, 12340) == 3840);
  assert(elapsed(0, 3840, 0, 99999) == 3840);
  assert(elapsed(1, 1500, 20000, 19000) == 1500);

  // 3-mode back button resolution
  assert(flip_resolve_back_action(0, true, true) == FLIP_BACK_ACT_EXIT);
  assert(flip_resolve_back_action(1, true, true) == FLIP_BACK_ACT_EXIT);
  assert(flip_resolve_back_action(2, true, true) == FLIP_BACK_ACT_EXIT);
  assert(flip_resolve_back_action(0, false, false) == FLIP_BACK_ACT_EXIT);
  assert(flip_resolve_back_action(0, false, true) == FLIP_BACK_ACT_EXIT);
  assert(flip_resolve_back_action(1, false, false) == FLIP_BACK_ACT_CAROUSEL);
  assert(flip_resolve_back_action(1, false, true) == FLIP_BACK_ACT_CAROUSEL);
  assert(flip_resolve_back_action(2, false, true) == FLIP_BACK_ACT_STEP_INTERNAL);
  assert(flip_resolve_back_action(2, false, false) == FLIP_BACK_ACT_CAROUSEL);

  puts("PASS: wrap navigation, Wakeup routing, back modes, 99-lap rollover, chunk count, timestamp math");
  return 0;
}
