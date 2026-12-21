#include "timer_model.h"

#include <string.h>

#define TIMER_SCHEMA_VERSION 1
#define TIMER_PERSIST_KEY 100

static char s_alarm_error[48];

static void cancel_wakeup(TimerModel *model) {
  if (model->wakeup_id >= 0) {
    wakeup_cancel((WakeupId)model->wakeup_id);
  }
  model->wakeup_id = -1;
  model->alarm_armed = 0;
}

static bool schedule_wakeup(TimerModel *model) {
  cancel_wakeup(model);
  s_alarm_error[0] = '\0';
  time_t wake_at = (time_t)model->end_epoch;
  time_t now = time(NULL);
  if (wake_at <= now) wake_at = now + 1;
  WakeupId result = wakeup_schedule(wake_at, FLIP_TIMER_WAKE_COOKIE, true);
  if (result < 0) {
    snprintf(s_alarm_error, sizeof(s_alarm_error), "Alarm unavailable (%ld)", (long)result);
    APP_LOG(APP_LOG_LEVEL_ERROR, "Wakeup scheduling failed: %ld", (long)result);
    return false;
  }
  model->wakeup_id = result;
  model->alarm_armed = 1;
  APP_LOG(APP_LOG_LEVEL_INFO, "Wakeup armed id=%ld at=%ld", (long)result,
          (long)model->end_epoch);
  return true;
}

void timer_model_reset(TimerModel *model) {
  if (model->version == TIMER_SCHEMA_VERSION && model->alarm_armed && model->wakeup_id >= 0) {
    cancel_wakeup(model);
  }
  memset(model, 0, sizeof(*model));
  model->version = TIMER_SCHEMA_VERSION;
  model->state = TIMER_IDLE;
  model->wakeup_id = -1;
  s_alarm_error[0] = '\0';
}

static bool valid(const TimerModel *model) {
  if (model->version != TIMER_SCHEMA_VERSION || model->state > TIMER_EXPIRED ||
      model->alarm_armed > 1 || model->alerted > 1 ||
      model->duration_sec < 0 || model->remaining_sec < 0) {
    return false;
  }
  if (model->state == TIMER_RUNNING && (model->duration_sec <= 0 || model->end_epoch <= 0)) {
    return false;
  }
  if (model->state == TIMER_PAUSED && (model->duration_sec <= 0 || model->remaining_sec <= 0)) {
    return false;
  }
  return true;
}

bool timer_model_load(TimerModel *model) {
  memset(model, 0, sizeof(*model));
  TimerModel stored;
  if (!persist_exists(TIMER_PERSIST_KEY) ||
      persist_read_data(TIMER_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      !valid(&stored)) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Timer persistence missing or invalid; reset");
    timer_model_reset(model);
    return false;
  }
  *model = stored;
  timer_model_reconcile(model, time(NULL));
  return true;
}

bool timer_model_save(const TimerModel *model) {
  return persist_write_data(TIMER_PERSIST_KEY, model, sizeof(*model)) == (int)sizeof(*model);
}

bool timer_model_start(TimerModel *model, int32_t duration_sec) {
  if (duration_sec <= 0) {
    return false;
  }
  model->version = TIMER_SCHEMA_VERSION;
  model->state = TIMER_RUNNING;
  model->duration_sec = duration_sec;
  model->remaining_sec = duration_sec;
  model->end_epoch = (int64_t)time(NULL) + duration_sec;
  model->alerted = 0;
  bool armed = schedule_wakeup(model);
  timer_model_save(model);
  return armed;
}

bool timer_model_pause(TimerModel *model) {
  if (model->state != TIMER_RUNNING) {
    return false;
  }
  model->remaining_sec = timer_model_remaining(model, time(NULL));
  cancel_wakeup(model);
  model->state = model->remaining_sec > 0 ? TIMER_PAUSED : TIMER_EXPIRED;
  timer_model_save(model);
  return model->state == TIMER_PAUSED;
}

bool timer_model_resume(TimerModel *model) {
  if (model->state != TIMER_PAUSED || model->remaining_sec <= 0) {
    return false;
  }
  model->state = TIMER_RUNNING;
  model->end_epoch = (int64_t)time(NULL) + model->remaining_sec;
  bool armed = schedule_wakeup(model);
  timer_model_save(model);
  return armed;
}

void timer_model_reconcile(TimerModel *model, time_t now) {
  if (model->state == TIMER_RUNNING) {
    int64_t remaining = model->end_epoch - (int64_t)now;
    if (remaining <= 0) {
      // A foreground refresh can beat the OS callback. Release that registration
      // before forgetting its ID, so it cannot conflict with the next countdown.
      cancel_wakeup(model);
      s_alarm_error[0] = '\0';
      model->remaining_sec = 0;
      model->state = TIMER_EXPIRED;
      timer_model_save(model);
    } else {
      model->remaining_sec = remaining > INT32_MAX ? INT32_MAX : (int32_t)remaining;
    }
  }
}

bool timer_model_handle_wakeup(TimerModel *model, WakeupId id, int32_t cookie) {
  if (cookie != FLIP_TIMER_WAKE_COOKIE || model->state != TIMER_RUNNING ||
      !model->alarm_armed || id != model->wakeup_id) {
    return false;
  }
  timer_model_reconcile(model, (time_t)model->end_epoch);
  return true;
}

int32_t timer_model_remaining(const TimerModel *model, time_t now) {
  if (model->state == TIMER_RUNNING) {
    int64_t remaining = model->end_epoch - (int64_t)now;
    if (remaining <= 0) return 0;
    return remaining > INT32_MAX ? INT32_MAX : (int32_t)remaining;
  }
  return model->state == TIMER_PAUSED ? model->remaining_sec : 0;
}

void timer_model_mark_alerted(TimerModel *model) {
  if (model->alerted) return;
  model->alerted = 1;
  timer_model_save(model);
}

const char *timer_model_alarm_error(void) {
  return s_alarm_error;
}
