#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "../src/c/pomodoro_model.h"

static uint8_t s_value[256];
static size_t s_length;
static WakeupId s_next_wakeup = 10;
static int s_cancel_count;

void time_ms(time_t *seconds, uint16_t *milliseconds) {
  *seconds = time(NULL);
  *milliseconds = 0;
}

bool persist_exists(uint32_t key) {
  return key == 420 && s_length > 0;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (key != 420 || size != s_length) return -1;
  memcpy(buffer, s_value, size);
  return (int)size;
}

int persist_write_data(uint32_t key, const void *buffer, size_t size) {
  if (key != 420 || size > sizeof(s_value)) return -1;
  memcpy(s_value, buffer, size);
  s_length = size;
  return (int)size;
}

WakeupId wakeup_schedule(time_t timestamp, int32_t cookie, bool notify_if_missed) {
  assert(timestamp > time(NULL));
  assert(cookie == FLIP_POMO_WAKE_COOKIE);
  assert(notify_if_missed);
  return s_next_wakeup++;
}

void wakeup_cancel(WakeupId wakeup_id) {
  assert(wakeup_id >= 0);
  ++s_cancel_count;
}

int main(void) {
  PomodoroModel pomo = {0};
  pomodoro_model_reset(&pomo, 25, 4);
  assert(pomo.state == POMO_IDLE && pomo.round == 1 && pomo.total_rounds == 4);
  assert(pomo.duration_sec == 1500 && pomodoro_model_remaining(&pomo, time(NULL)) == 1500);

  // Full 4-round Pomodoro cycle: Work -> Short Break -> ... -> Round 4 Long Break -> Round 1.
  assert(pomodoro_model_advance(&pomo, 25, 5, 15, 4));
  assert(pomo.state == POMO_WORK_RUNNING && pomo.round == 1 && !pomo.is_long_break);
  assert(pomodoro_model_pause(&pomo));
  assert(pomo.state == POMO_WORK_PAUSED && !pomo.alarm_armed);
  assert(pomodoro_model_resume(&pomo));
  assert(pomo.state == POMO_WORK_RUNNING && pomo.alarm_armed);

  WakeupId wid = pomo.wakeup_id;
  assert(!pomodoro_model_handle_wakeup(&pomo, wid + 1, FLIP_POMO_WAKE_COOKIE));
  assert(!pomodoro_model_handle_wakeup(&pomo, wid, 0x1234));
  assert(pomodoro_model_handle_wakeup(&pomo, wid, FLIP_POMO_WAKE_COOKIE));
  assert(pomo.state == POMO_WORK_DONE && !pomo.alarm_armed);

  for (uint8_t r = 1; r <= 3; ++r) {
    assert(pomodoro_model_advance(&pomo, 25, 5, 15, 4));
    assert(pomo.state == POMO_BREAK_RUNNING && pomo.round == r && !pomo.is_long_break);
    assert(pomo.duration_sec == 300);
    pomodoro_model_reconcile(&pomo, (time_t)pomo.end_epoch);
    assert(pomo.state == POMO_BREAK_DONE);
    assert(pomodoro_model_advance(&pomo, 25, 5, 15, 4));
    assert(pomo.state == POMO_WORK_RUNNING && pomo.round == r + 1);
  }

  // Round 4 finishes into Long Break, then wraps back to Round 1.
  assert(pomodoro_model_advance(&pomo, 25, 5, 15, 4));
  assert(pomo.state == POMO_BREAK_RUNNING && pomo.round == 4 && pomo.is_long_break);
  assert(pomo.duration_sec == 900);

  PomodoroModel restored = {0};
  assert(pomodoro_model_load(&restored, 25, 4));
  assert(restored.state == POMO_BREAK_RUNNING && restored.is_long_break && restored.round == 4);

  assert(pomodoro_model_advance(&restored, 25, 5, 15, 4));
  assert(restored.state == POMO_WORK_RUNNING && restored.round == 1 && !restored.is_long_break);

  pomodoro_model_reset(&restored, 25, 4);
  assert(restored.state == POMO_IDLE && !restored.alarm_armed && s_cancel_count > 0);
  assert(pomodoro_model_alarm_error()[0] == '\0');

  puts("PASS: Pomodoro cycle, short/long breaks, round wrap, pause/resume, wakeup, persistence");
  return 0;
}
