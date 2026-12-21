#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/interval_model.h"

static uint8_t s_buf[128];
static size_t s_len;
static time_t s_now = 1700000000;
static WakeupId s_next_id = 10;
static int s_canceled = 0;

time_t time(time_t *t) {
  if (t) *t = s_now;
  return s_now;
}

bool persist_exists(uint32_t key) { return key == 450 && s_len > 0; }
int persist_read_data(uint32_t key, void *buf, size_t size) {
  if (key != 450 || size != s_len) return -1;
  memcpy(buf, s_buf, size);
  return (int)size;
}
int persist_write_data(uint32_t key, const void *buf, size_t size) {
  if (key != 450 || size > sizeof(s_buf)) return -1;
  memcpy(s_buf, buf, size);
  s_len = size;
  return (int)size;
}

WakeupId wakeup_schedule(time_t timestamp, int32_t cookie, bool notify_if_missed) {
  (void)timestamp;
  (void)notify_if_missed;
  assert(cookie == FLIP_INTERVAL_WAKE_COOKIE);
  return s_next_id++;
}
void wakeup_cancel(WakeupId wakeup_id) {
  (void)wakeup_id;
  s_canceled++;
}

int main(void) {
  IntervalModel m;
  assert(!interval_model_load(&m, 30, 15, 6));
  assert(m.state == INTERVAL_IDLE && m.work_sec == 30 && m.rest_sec == 15 && m.total_rounds == 6 && m.round == 1);

  // Clamping
  interval_model_reset(&m, 1, 999, 99);
  assert(m.work_sec == 5 && m.rest_sec == 180 && m.total_rounds == 20);

  // Start 30s/15s x 3 rounds
  interval_model_reset(&m, 30, 15, 3);
  assert(interval_model_start(&m));
  assert(m.state == INTERVAL_WORK_RUNNING && m.round == 1 && interval_model_remaining(&m, s_now) == 30);

  // Pause & resume
  s_now += 10;
  assert(interval_model_pause(&m));
  assert(m.state == INTERVAL_WORK_PAUSED && m.remaining_sec == 20);
  s_now += 50;
  assert(interval_model_remaining(&m, s_now) == 20);
  assert(interval_model_resume(&m));
  assert(m.state == INTERVAL_WORK_RUNNING && interval_model_remaining(&m, s_now) == 20);

  // Reconcile single transition: Work R1 -> Rest R1
  s_now += 20;
  assert(interval_model_reconcile(&m, s_now) == INTERVAL_EVT_TO_REST);
  assert(m.state == INTERVAL_REST_RUNNING && m.round == 1 && interval_model_remaining(&m, s_now) == 15);

  // Reconcile multi-phase jump: skip Rest R1 (15s) + Work R2 (30s) -> lands inside Rest R2 with 10s left
  s_now += 50;
  assert(interval_model_reconcile(&m, s_now) == INTERVAL_EVT_TO_REST);
  assert(m.state == INTERVAL_REST_RUNNING && m.round == 2 && interval_model_remaining(&m, s_now) == 10);

  // Skip Rest R2 -> Work R3
  assert(interval_model_skip(&m) == INTERVAL_EVT_TO_WORK);
  assert(m.state == INTERVAL_WORK_RUNNING && m.round == 3);

  // Wakeup finishes final round -> COMPLETE
  WakeupId wid = m.wakeup_id;
  s_now = (time_t)m.end_epoch;
  IntervalEvent evt = INTERVAL_EVT_NONE;
  assert(interval_model_handle_wakeup(&m, wid, FLIP_INTERVAL_WAKE_COOKIE, &evt));
  assert(evt == INTERVAL_EVT_COMPLETE && m.state == INTERVAL_COMPLETE && interval_model_remaining(&m, s_now) == 0);

  // Alerted flag deduplication
  interval_model_mark_alerted(&m);
  assert(m.alerted == 1);

  // Persist round-trip
  IntervalModel restored;
  assert(interval_model_load(&restored, 30, 15, 6));
  assert(restored.state == INTERVAL_COMPLETE && restored.alerted == 1 && restored.total_rounds == 3);

  // Corrupt persist resets cleanly
  s_buf[0] = 0xFF;
  assert(!interval_model_load(&restored, 20, 10, 8));
  assert(restored.state == INTERVAL_IDLE && restored.work_sec == 20 && restored.total_rounds == 8);

  puts("PASS: interval model HIIT phases, multi-phase reconcile, pause/resume, skip, wakeup, persist");
  return 0;
}
