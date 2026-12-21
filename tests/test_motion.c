#include <assert.h>
#include <stdio.h>
#include "../src/c/motion.h"

int main(void) {
  FlipPogoFrame a = flip_pogo_frame(0, 228, 1);
  assert(a.old_icon_y == 0 && a.new_icon_y == 260);
  a = flip_pogo_frame(33, 228, 1);
  assert(a.scale_x > 1000 && a.scale_y < 1000); // Anticipation squash.
  a = flip_pogo_frame(99, 228, 1);
  assert(a.scale_x < 1000 && a.scale_y > 1000); // Airborne stretch.
  a = flip_pogo_frame(165, 228, 1);
  assert(a.new_icon_y < 0); // One landing overshoot.
  for (unsigned t = 0; t <= 240; ++t) {
    a = flip_pogo_frame(t, 228, 1);
    FlipPogoFrame b = flip_pogo_frame(t, 228, -1);
    assert(a.new_icon_y == -b.new_icon_y && a.old_name_y == -b.old_name_y);
    assert(a.scale_x > 0 && a.scale_y > 0);
  }
  a = flip_pogo_frame(FLIP_POGO_MS, 228, 1);
  assert(a.new_icon_y == 0 && a.new_name_y == 0 && a.scale_x == 1000 && a.scale_y == 1000);
  assert(flip_punch_width(0, 200) == 200 && flip_punch_width(40, 200) == 200);
  int last = 200;
  for (unsigned t = 0; t <= FLIP_PUNCH_MS; ++t) {
    int width = flip_punch_width(t, 200);
    assert(width >= 0 && width <= last);
    assert(flip_punch_nudge(t) >= 0 && flip_punch_nudge(t) <= 13);
    last = width;
  }
  assert(flip_punch_width(FLIP_PUNCH_MS, 200) == 0);
  unsigned elapsed = 0;
  while (elapsed < FLIP_PUNCH_MS) elapsed += flip_motion_next_delay(elapsed, FLIP_PUNCH_MS);
  assert(elapsed == 200 && flip_motion_next_delay(198, 200) == 2);
  assert(flip_motion_next_delay(200, 200) == 0);
  assert(flip_feedback_y(0, 0, 1) == 0);
  for (unsigned duration = 100; duration <= 200; ++duration) {
    for (unsigned t = 0; t < duration; ++t) {
      int y = flip_feedback_y(t, duration, 1);
      assert(y >= -1 && y <= 6);
      assert(y == -flip_feedback_y(t, duration, -1));
      int progress = flip_settle_progress(t, duration);
      assert(progress >= 0 && progress <= 1060);
    }
    assert(flip_feedback_y(duration, duration, 1) == 0);
    assert(flip_feedback_y(duration + 1, duration, 1) == 0);
  }
  assert(flip_feedback_y(30, 150, 1) == 6);
  assert(flip_feedback_y(30, 150, -1) == -6);
  assert(flip_settle_progress(0, 180) == 0);
  assert(flip_settle_progress(108, 180) == 1060);
  assert(flip_settle_progress(180, 180) == 1000);

  // PebbleOS rail nudge: -5 held, monotonic ease-out back to 0 at 144 ms.
  assert(flip_rail_nudge_x(true, 0) == -5);
  assert(flip_rail_nudge_x(true, 500) == -5);
  assert(flip_rail_nudge_x(false, 0) == -5);
  int16_t prev_nudge = -5;
  for (unsigned t = 0; t <= FLIP_RAIL_RELEASE_MS; ++t) {
    int16_t nx = flip_rail_nudge_x(false, (uint16_t)t);
    assert(nx >= prev_nudge && nx <= 0);
    prev_nudge = nx;
  }
  assert(flip_rail_nudge_x(false, FLIP_RAIL_RELEASE_MS) == 0);
  assert(flip_rail_nudge_x(false, 999) == 0);

  // Linger tug-then-snap curves.
  assert(flip_linger_tug_duration(500) == 220);
  assert(flip_linger_tug_duration(1500) == 555);
  assert(flip_linger_tug_duration(5000) == 650);
  uint16_t tug_ms = flip_linger_tug_duration(1500);
  FlipTugFrame t0 = flip_linger_tug_frame(0, tug_ms);
  assert(t0.icon_x == 0 && t0.name_x == 0 && t0.scale_x == 1000 && t0.scale_y == 1000);
  int16_t last_ix = 0;
  for (unsigned t = 0; t <= tug_ms; ++t) {
    FlipTugFrame tf = flip_linger_tug_frame((uint16_t)t, tug_ms);
    assert(tf.icon_x <= last_ix && tf.icon_x >= -22);
    assert(tf.name_x <= 0 && tf.name_x >= -10);
    assert(tf.scale_x >= 1000 && tf.scale_x <= 1240);
    assert(tf.scale_y <= 1000 && tf.scale_y >= 880);
    last_ix = tf.icon_x;
  }
  FlipTugFrame tend = flip_linger_tug_frame(tug_ms, tug_ms);
  assert(tend.icon_x == -22 && tend.scale_x == 1240 && tend.scale_y == 880);
  FlipTugFrame s0 = flip_linger_snap_frame(0, 200);
  assert(s0.icon_x == -22 && s0.name_x == -10);
  for (unsigned t = 0; t <= FLIP_LINGER_SNAP_MS; ++t) {
    FlipTugFrame sf = flip_linger_snap_frame((uint16_t)t, 200);
    assert(sf.scale_x > 0 && sf.scale_y > 0);
  }
  FlipTugFrame send = flip_linger_snap_frame(FLIP_LINGER_SNAP_MS, 200);
  assert(send.icon_x <= -248 && send.name_x <= -248);

  // Simultaneous wipe during linger snap: monotonic width -> 0 with no dead pause.
  assert(flip_linger_wipe_width(0, 200) == 200);
  assert(flip_linger_wipe_width(20, 200) < 200);
  int prev_w = 200;
  for (unsigned t = 0; t <= FLIP_LINGER_SNAP_MS; ++t) {
    int w = flip_linger_wipe_width((uint16_t)t, 200);
    assert(w >= 0 && w <= prev_w);
    prev_w = w;
  }
  assert(flip_linger_wipe_width(FLIP_LINGER_SNAP_MS, 200) == 0);

  // Reverse back-to-carousel reveal: left-to-right wipe + elastic settle from left.
  assert(flip_return_reveal_x(0, 200) == 0);
  int prev_rx = 0;
  for (unsigned t = 0; t <= FLIP_RETURN_CAROUSEL_MS; ++t) {
    int rx = flip_return_reveal_x((uint16_t)t, 200);
    assert(rx >= prev_rx && rx <= 200);
    prev_rx = rx;
  }
  assert(flip_return_reveal_x(FLIP_RETURN_CAROUSEL_MS, 200) == 200);
  FlipTugFrame r0 = flip_return_carousel_frame(0, 200);
  assert(r0.icon_x == -124 && r0.name_x == -112 && r0.scale_x == 1240 && r0.scale_y == 880);
  FlipTugFrame rend = flip_return_carousel_frame(FLIP_RETURN_CAROUSEL_MS, 200);
  assert(rend.icon_x == 0 && rend.name_x == 0 && rend.scale_x == 1000 && rend.scale_y == 1000);

  // Entry animation easing helpers & durations for all 12 tiles.
  assert(flip_ease_out_cubic(0) == 0);
  assert(flip_ease_out_cubic(500) == 875);
  assert(flip_ease_out_cubic(1000) == 1000);
  assert(flip_ease_out_cubic(1200) == 1000);
  int16_t prev_c = 0;
  for (uint16_t t = 0; t <= 1000; t += 25) {
    int16_t v = flip_ease_out_cubic(t);
    assert(v >= prev_c && v <= 1000);
    prev_c = v;
  }
  assert(flip_ease_out_back(0) == 0);
  assert(flip_ease_out_back(1000) == 1000);
  assert(flip_ease_out_back(1500) == 1000);
  int16_t peak_back = 0;
  for (uint16_t t = 0; t <= 1000; t += 10) {
    int16_t v = flip_ease_out_back(t);
    if (v > peak_back) peak_back = v;
  }
  assert(peak_back > 1050 && peak_back < 1150);
  for (uint8_t tile = 0; tile < 12; ++tile) {
    uint16_t d = flip_tile_entry_duration(tile);
    assert(d >= 300 && d <= 360);
  }
  assert(flip_tile_entry_duration(9) == 360);
  assert(flip_tile_entry_duration(10) == 340);
  assert(flip_tile_entry_duration(11) == 360);

  puts("PASS: Pogo, Punch, Rail Nudge, Linger Tug-Snap, Return Reveal, entry easings and bounded utility feedback");
}
