#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/compass_logic.h"

#define TEST_TRIG_MAX 0x10000

int main(void) {
  assert(compass_clockwise_degrees(0, TEST_TRIG_MAX) == 0);
  // Pebble magnetic_heading increases counter-clockwise: TRIG_MAX/4 is West (270 deg).
  assert(compass_clockwise_degrees(TEST_TRIG_MAX / 4, TEST_TRIG_MAX) == 270);
  assert(compass_clockwise_degrees(TEST_TRIG_MAX / 2, TEST_TRIG_MAX) == 180);
  assert(compass_clockwise_degrees(3 * TEST_TRIG_MAX / 4, TEST_TRIG_MAX) == 90);

  assert(strcmp(compass_cardinal_label(0), "N") == 0);
  assert(strcmp(compass_cardinal_label(22), "N") == 0);
  assert(strcmp(compass_cardinal_label(23), "NE") == 0);
  assert(strcmp(compass_cardinal_label(90), "E") == 0);
  assert(strcmp(compass_cardinal_label(135), "SE") == 0);
  assert(strcmp(compass_cardinal_label(180), "S") == 0);
  assert(strcmp(compass_cardinal_label(225), "SW") == 0);
  assert(strcmp(compass_cardinal_label(270), "W") == 0);
  assert(strcmp(compass_cardinal_label(315), "NW") == 0);
  assert(strcmp(compass_cardinal_label(359), "N") == 0);

  // Lock East (90 deg CW = TEST_TRIG_MAX/4). When facing North (heading=0), marker sits at 3 o'clock.
  int32_t lock_east = TEST_TRIG_MAX / 4;
  assert(compass_locked_screen_angle(0, lock_east, TEST_TRIG_MAX) == TEST_TRIG_MAX / 4);
  // When turned to face East (heading=3*TRIG_MAX/4 CCW), marker sits at 12 o'clock (0).
  assert(compass_locked_screen_angle(3 * TEST_TRIG_MAX / 4, lock_east, TEST_TRIG_MAX) == 0);

  puts("PASS: Compass degrees, cardinal labels, and locked course bezel angles");
  return 0;
}
