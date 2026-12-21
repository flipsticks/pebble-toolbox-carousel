#include "pomodoro_model.h"

#include <string.h>

#define POMO_SCHEMA_VERSION 1
#define POMO_PERSIST_KEY 420

static char s_pomo_alarm_error[48];

static uint8_t clamp_rounds(uint8_t rounds) {
  if (rounds < 2) return 2;
  if (rounds > 8) return 8;
  return rounds;
}

static uint8_t clamp_minutes(uint8_t minutes, uint8_t lo, uint8_t hi) {
  if (minutes < lo) return lo;
  if (minutes > hi) return hi;
  return minutes;
}

static void cancel_wakeup(PomodoroModel *model) {
  if (model->wakeup_id >= 0) {
    wakeup_cancel((WakeupId)model->wakeup_id);
  }
  model->wakeup_id = -1;
  model->alarm_armed = 0;
}

static bool schedule_wakeup(PomodoroModel *model) {
  cancel_wakeup(model);
  s_pomo_alarm_error[0] = '\0';
  time_t wake_at = (time_t)model->end_epoch;
  time_t now = time(NULL);
  if (wake_at <= now) wake_at = now + 1;
  WakeupId result = wakeup_schedule(wake_at, FLIP_POMO_WAKE_COOKIE, true);
  if (result < 0) {
    snprintf(s_pomo_alarm_error, sizeof(s_pomo_alarm_error), "Alarm unavailable (%ld)",
             (long)result);
    APP_LOG(APP_LOG_LEVEL_ERROR, "Pomodoro wakeup failed: %ld", (long)result);
    return false;
  }
  model->wakeup_id = result;
  model->alarm_armed = 1;
  return true;
}

static bool is_running(const PomodoroModel *model) {
  return model->state == POMO_WORK_RUNNING || model->state == POMO_BREAK_RUNNING;
}

static bool is_paused(const PomodoroModel *model) {
  return model->state == POMO_WORK_PAUSED || model->state == POMO_BREAK_PAUSED;
}

static bool valid(const PomodoroModel *model) {
  if (model->version != POMO_SCHEMA_VERSION || model->state > POMO_BREAK_DONE ||
      model->is_long_break > 1 || model->alarm_armed > 1 || model->alerted > 1 ||
      model->round < 1 || model->total_rounds < 2 || model->total_rounds > 8 ||
      model->round > model->total_rounds || model->duration_sec <= 0 ||
      model->remaining_sec < 0 || model->remaining_sec > model->duration_sec) {
    return false;
  }
  if (is_running(model) && model->end_epoch <= 0) return false;
  if (is_paused(model) && model->remaining_sec <= 0) return false;
  return true;
}

void pomodoro_model_reset(PomodoroModel *model, uint8_t work_min, uint8_t rounds) {
  if (model->version == POMO_SCHEMA_VERSION && model->alarm_armed && model->wakeup_id >= 0) {
    cancel_wakeup(model);
  }
  memset(model, 0, sizeof(*model));
  model->version = POMO_SCHEMA_VERSION;
  model->state = POMO_IDLE;
  model->round = 1;
  model->total_rounds = clamp_rounds(rounds);
  model->duration_sec = (int32_t)clamp_minutes(work_min, 5, 90) * 60;
  model->remaining_sec = model->duration_sec;
  model->wakeup_id = -1;
  s_pomo_alarm_error[0] = '\0';
}

bool pomodoro_model_load(PomodoroModel *model, uint8_t work_min, uint8_t rounds) {
  memset(model, 0, sizeof(*model));
  PomodoroModel stored;
  if (!persist_exists(POMO_PERSIST_KEY) ||
      persist_read_data(POMO_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      !valid(&stored)) {
    pomodoro_model_reset(model, work_min, rounds);
    return false;
  }
  *model = stored;
  pomodoro_model_reconcile(model, time(NULL));
  return true;
}

bool pomodoro_model_save(const PomodoroModel *model) {
  return persist_write_data(POMO_PERSIST_KEY, model, sizeof(*model)) == (int)sizeof(*model);
}

static bool start_phase(PomodoroModel *model, PomodoroState state, int32_t duration_sec,
                        uint8_t is_long_break) {
  if (duration_sec <= 0) return false;
  model->version = POMO_SCHEMA_VERSION;
  model->state = state;
  model->is_long_break = is_long_break;
  model->duration_sec = duration_sec;
  model->remaining_sec = duration_sec;
  model->end_epoch = (int64_t)time(NULL) + duration_sec;
  model->alerted = 0;
  bool armed = schedule_wakeup(model);
  pomodoro_model_save(model);
  return armed;
}

bool pomodoro_model_start_work(PomodoroModel *model, uint8_t work_min, uint8_t rounds) {
  rounds = clamp_rounds(rounds);
  if (model->round < 1 || model->round > rounds) model->round = 1;
  model->total_rounds = rounds;
  return start_phase(model, POMO_WORK_RUNNING, (int32_t)clamp_minutes(work_min, 5, 90) * 60, 0);
}

bool pomodoro_model_start_break(PomodoroModel *model, uint8_t break_min, uint8_t long_break_min,
                                uint8_t rounds) {
  rounds = clamp_rounds(rounds);
  if (model->round < 1) model->round = 1;
  if (model->round > rounds) model->round = rounds;
  model->total_rounds = rounds;
  bool long_break = model->round >= rounds;
  uint8_t mins = long_break ? clamp_minutes(long_break_min, 5, 60) : clamp_minutes(break_min, 1, 30);
  return start_phase(model, POMO_BREAK_RUNNING, (int32_t)mins * 60, long_break ? 1 : 0);
}

bool pomodoro_model_advance(PomodoroModel *model, uint8_t work_min, uint8_t break_min,
                            uint8_t long_break_min, uint8_t rounds) {
  rounds = clamp_rounds(rounds);
  model->total_rounds = rounds;
  if (model->state == POMO_IDLE) {
    model->round = 1;
    return pomodoro_model_start_work(model, work_min, rounds);
  }
  if (model->state == POMO_WORK_RUNNING || model->state == POMO_WORK_PAUSED ||
      model->state == POMO_WORK_DONE) {
    return pomodoro_model_start_break(model, break_min, long_break_min, rounds);
  }
  if (model->is_long_break || model->round >= rounds) model->round = 1;
  else model->round++;
  return pomodoro_model_start_work(model, work_min, rounds);
}

bool pomodoro_model_pause(PomodoroModel *model) {
  if (!is_running(model)) return false;
  model->remaining_sec = pomodoro_model_remaining(model, time(NULL));
  cancel_wakeup(model);
  if (model->remaining_sec <= 0) {
    model->state = model->state == POMO_WORK_RUNNING ? POMO_WORK_DONE : POMO_BREAK_DONE;
    pomodoro_model_save(model);
    return false;
  }
  model->state = model->state == POMO_WORK_RUNNING ? POMO_WORK_PAUSED : POMO_BREAK_PAUSED;
  pomodoro_model_save(model);
  return true;
}

bool pomodoro_model_resume(PomodoroModel *model) {
  if (!is_paused(model) || model->remaining_sec <= 0) return false;
  model->state = model->state == POMO_WORK_PAUSED ? POMO_WORK_RUNNING : POMO_BREAK_RUNNING;
  model->end_epoch = (int64_t)time(NULL) + model->remaining_sec;
  bool armed = schedule_wakeup(model);
  pomodoro_model_save(model);
  return armed;
}

void pomodoro_model_reconcile(PomodoroModel *model, time_t now) {
  if (!is_running(model)) return;
  int64_t remaining = model->end_epoch - (int64_t)now;
  if (remaining <= 0) {
    cancel_wakeup(model);
    s_pomo_alarm_error[0] = '\0';
    model->remaining_sec = 0;
    model->state = model->state == POMO_WORK_RUNNING ? POMO_WORK_DONE : POMO_BREAK_DONE;
    pomodoro_model_save(model);
  } else {
    model->remaining_sec = remaining > INT32_MAX ? INT32_MAX : (int32_t)remaining;
  }
}

bool pomodoro_model_handle_wakeup(PomodoroModel *model, WakeupId id, int32_t cookie) {
  if (cookie != FLIP_POMO_WAKE_COOKIE || !is_running(model) || !model->alarm_armed ||
      id != model->wakeup_id) {
    return false;
  }
  pomodoro_model_reconcile(model, (time_t)model->end_epoch);
  return true;
}

int32_t pomodoro_model_remaining(const PomodoroModel *model, time_t now) {
  if (is_running(model)) {
    int64_t remaining = model->end_epoch - (int64_t)now;
    if (remaining <= 0) return 0;
    return remaining > INT32_MAX ? INT32_MAX : (int32_t)remaining;
  }
  if (model->state == POMO_WORK_DONE || model->state == POMO_BREAK_DONE) return 0;
  return model->remaining_sec;
}

void pomodoro_model_mark_alerted(PomodoroModel *model) {
  if (model->alerted) return;
  model->alerted = 1;
  pomodoro_model_save(model);
}

const char *pomodoro_model_alarm_error(void) {
  return s_pomo_alarm_error;
}
