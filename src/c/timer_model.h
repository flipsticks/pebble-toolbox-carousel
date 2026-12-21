#pragma once

#include <pebble.h>

typedef enum {
  TIMER_IDLE = 0,
  TIMER_RUNNING = 1,
  TIMER_PAUSED = 2,
  TIMER_EXPIRED = 3,
} TimerRunState;

typedef struct {
  uint16_t version;
  uint16_t state;
  int32_t duration_sec;
  int32_t remaining_sec;
  int64_t end_epoch;
  int32_t wakeup_id;
  uint8_t alarm_armed;
  uint8_t alerted;
  uint16_t reserved;
} TimerModel;

void timer_model_reset(TimerModel *model);
bool timer_model_load(TimerModel *model);
bool timer_model_save(const TimerModel *model);
bool timer_model_start(TimerModel *model, int32_t duration_sec);
bool timer_model_pause(TimerModel *model);
bool timer_model_resume(TimerModel *model);
void timer_model_reconcile(TimerModel *model, time_t now);
bool timer_model_handle_wakeup(TimerModel *model, WakeupId id, int32_t cookie);
int32_t timer_model_remaining(const TimerModel *model, time_t now);
void timer_model_mark_alerted(TimerModel *model);
const char *timer_model_alarm_error(void);

#define FLIP_TIMER_WAKE_COOKIE 0x464C4950
