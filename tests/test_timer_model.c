#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "../src/c/timer_model.h"

static uint8_t s_value[256];
static size_t s_length;
static WakeupId s_schedule_result = 7;
static int s_cancel_count;

void time_ms(time_t *seconds, uint16_t *milliseconds) {
  *seconds = time(NULL);
  *milliseconds = 0;
}

bool persist_exists(uint32_t key) {
  return key == 100 && s_length > 0;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (key != 100 || size != s_length) return -1;
  memcpy(buffer, s_value, size);
  return (int)size;
}

int persist_write_data(uint32_t key, const void *buffer, size_t size) {
  if (key != 100 || size > sizeof(s_value)) return -1;
  memcpy(s_value, buffer, size);
  s_length = size;
  return (int)size;
}

WakeupId wakeup_schedule(time_t timestamp, int32_t cookie, bool notify_if_missed) {
  assert(timestamp > time(NULL));
  assert(cookie == FLIP_TIMER_WAKE_COOKIE);
  assert(notify_if_missed);
  return s_schedule_result;
}

void wakeup_cancel(WakeupId wakeup_id) {
  assert(wakeup_id >= 0);
  ++s_cancel_count;
}

int main(void) {
  TimerModel timer = {0};
  timer_model_reset(&timer);
  assert(timer.state == TIMER_IDLE);
  assert(timer_model_start(&timer, 300));
  assert(timer.state == TIMER_RUNNING);
  assert(timer.alarm_armed == 1);
  assert(timer.wakeup_id == 7);

  TimerModel restored;
  assert(timer_model_load(&restored));
  assert(restored.state == TIMER_RUNNING);
  assert(restored.alarm_armed == 1);
  assert(timer_model_remaining(&restored, time(NULL)) > 295);

  WakeupId first_alarm = restored.wakeup_id;
  assert(timer_model_pause(&restored));
  assert(restored.state == TIMER_PAUSED);
  assert(restored.alarm_armed == 0);
  assert(s_cancel_count >= 1);
  assert(!timer_model_handle_wakeup(&restored, first_alarm, FLIP_TIMER_WAKE_COOKIE));
  s_schedule_result = 8;
  assert(timer_model_resume(&restored));
  assert(restored.state == TIMER_RUNNING);
  assert(!timer_model_handle_wakeup(&restored, first_alarm, FLIP_TIMER_WAKE_COOKIE));
  assert(!timer_model_handle_wakeup(&restored, restored.wakeup_id, 0));
  assert(restored.state == TIMER_RUNNING);
  assert(timer_model_handle_wakeup(&restored, 8, FLIP_TIMER_WAKE_COOKIE));
  assert(restored.state == TIMER_EXPIRED);
  assert(!timer_model_handle_wakeup(&restored, 8, FLIP_TIMER_WAKE_COOKIE));
  assert(timer_model_remaining(&restored, time(NULL)) == 0);

  assert(timer_model_start(&restored, 60));
  int cancel_count = s_cancel_count;
  timer_model_reconcile(&restored, (time_t)restored.end_epoch);
  assert(s_cancel_count == cancel_count + 1);
  assert(restored.state == TIMER_EXPIRED && !restored.alarm_armed);
  timer_model_reset(&restored);
  assert(timer_model_save(&restored));
  assert(!timer_model_handle_wakeup(&restored, 8, FLIP_TIMER_WAKE_COOKIE));
  assert(timer_model_load(&restored));
  assert(restored.state == TIMER_IDLE && !restored.alarm_armed);
  s_schedule_result = -8;
  assert(!timer_model_start(&restored, 60));
  assert(restored.state == TIMER_RUNNING);
  assert(restored.alarm_armed == 0);
  assert(timer_model_alarm_error()[0] != '\0');
  timer_model_reconcile(&restored, (time_t)restored.end_epoch + 1);
  assert(restored.state == TIMER_EXPIRED);
  assert(timer_model_alarm_error()[0] == '\0');

  puts("PASS: actual Timer model persists, pauses/resumes, expires, and reports Wakeup failure");
  return 0;
}
