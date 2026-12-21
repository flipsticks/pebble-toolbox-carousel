#pragma once

#include <pebble.h>

typedef enum {
  POMO_IDLE = 0,
  POMO_WORK_RUNNING = 1,
  POMO_WORK_PAUSED = 2,
  POMO_BREAK_RUNNING = 3,
  POMO_BREAK_PAUSED = 4,
  POMO_WORK_DONE = 5,
  POMO_BREAK_DONE = 6,
} PomodoroState;

typedef struct {
  uint16_t version;
  uint16_t state;
  uint8_t round;
  uint8_t total_rounds;
  uint8_t is_long_break;
  uint8_t alarm_armed;
  uint8_t alerted;
  uint8_t reserved[3];
  int32_t duration_sec;
  int32_t remaining_sec;
  int64_t end_epoch;
  int32_t wakeup_id;
} PomodoroModel;

void pomodoro_model_reset(PomodoroModel *model, uint8_t work_min, uint8_t rounds);
bool pomodoro_model_load(PomodoroModel *model, uint8_t work_min, uint8_t rounds);
bool pomodoro_model_save(const PomodoroModel *model);
bool pomodoro_model_start_work(PomodoroModel *model, uint8_t work_min, uint8_t rounds);
bool pomodoro_model_start_break(PomodoroModel *model, uint8_t break_min, uint8_t long_break_min,
                                uint8_t rounds);
bool pomodoro_model_advance(PomodoroModel *model, uint8_t work_min, uint8_t break_min,
                            uint8_t long_break_min, uint8_t rounds);
bool pomodoro_model_pause(PomodoroModel *model);
bool pomodoro_model_resume(PomodoroModel *model);
void pomodoro_model_reconcile(PomodoroModel *model, time_t now);
bool pomodoro_model_handle_wakeup(PomodoroModel *model, WakeupId id, int32_t cookie);
int32_t pomodoro_model_remaining(const PomodoroModel *model, time_t now);
void pomodoro_model_mark_alerted(PomodoroModel *model);
const char *pomodoro_model_alarm_error(void);

#define FLIP_POMO_WAKE_COOKIE 0x504F4D4F
