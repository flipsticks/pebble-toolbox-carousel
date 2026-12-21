#include "interval_model.h"

#include <limits.h>
#include <string.h>

#define INTERVAL_SCHEMA_VERSION 1
#define INTERVAL_PERSIST_KEY 450

static char s_interval_alarm_error[48];

static uint16_t clamp_u16(uint16_t val, uint16_t lo, uint16_t hi) {
  if (val < lo) return lo;
  if (val > hi) return hi;
  return val;
}

static uint8_t clamp_rounds(uint8_t rounds) {
  if (rounds < 2) return 2;
  if (rounds > 20) return 20;
  return rounds;
}

bool interval_model_is_running(const IntervalModel *model) {
  return model->state == INTERVAL_WORK_RUNNING || model->state == INTERVAL_REST_RUNNING;
}

bool interval_model_is_paused(const IntervalModel *model) {
  return model->state == INTERVAL_WORK_PAUSED || model->state == INTERVAL_REST_PAUSED;
}

bool interval_model_is_rest(const IntervalModel *model) {
  return model->state == INTERVAL_REST_RUNNING || model->state == INTERVAL_REST_PAUSED;
}

static void cancel_wakeup(IntervalModel *model) {
  if (model->wakeup_id >= 0) {
    wakeup_cancel((WakeupId)model->wakeup_id);
  }
  model->wakeup_id = -1;
  model->alarm_armed = 0;
}

static bool schedule_wakeup(IntervalModel *model, time_t now) {
  cancel_wakeup(model);
  s_interval_alarm_error[0] = '\0';
  time_t wake_at = (time_t)model->end_epoch;
  if (wake_at <= now) wake_at = now + 1;
  WakeupId result = wakeup_schedule(wake_at, FLIP_INTERVAL_WAKE_COOKIE, true);
  if (result < 0) {
    snprintf(s_interval_alarm_error, sizeof(s_interval_alarm_error), "Alarm unavailable (%ld)",
             (long)result);
    APP_LOG(APP_LOG_LEVEL_ERROR, "Interval wakeup failed: %ld", (long)result);
    return false;
  }
  model->wakeup_id = result;
  model->alarm_armed = 1;
  return true;
}

static bool valid(const IntervalModel *model) {
  if (model->version != INTERVAL_SCHEMA_VERSION || model->state > INTERVAL_COMPLETE ||
      model->alarm_armed > 1 || model->alerted > 1 ||
      model->work_sec < 5 || model->work_sec > 300 ||
      model->rest_sec < 5 || model->rest_sec > 180 ||
      model->total_rounds < 2 || model->total_rounds > 20 ||
      model->round < 1 || model->round > model->total_rounds ||
      model->duration_sec <= 0 || model->remaining_sec < 0 ||
      model->remaining_sec > model->duration_sec) {
    return false;
  }
  if (interval_model_is_running(model) && model->end_epoch <= 0) return false;
  if (interval_model_is_paused(model) && model->remaining_sec <= 0) return false;
  return true;
}

void interval_model_reset(IntervalModel *model, uint16_t work_sec, uint16_t rest_sec, uint8_t rounds) {
  if (model->version == INTERVAL_SCHEMA_VERSION && model->alarm_armed && model->wakeup_id >= 0) {
    cancel_wakeup(model);
  }
  memset(model, 0, sizeof(*model));
  model->version = INTERVAL_SCHEMA_VERSION;
  model->state = INTERVAL_IDLE;
  model->round = 1;
  model->total_rounds = clamp_rounds(rounds);
  model->work_sec = clamp_u16(work_sec, 5, 300);
  model->rest_sec = clamp_u16(rest_sec, 5, 180);
  model->duration_sec = (int32_t)model->work_sec;
  model->remaining_sec = model->duration_sec;
  model->wakeup_id = -1;
  s_interval_alarm_error[0] = '\0';
}

bool interval_model_load(IntervalModel *model, uint16_t work_sec, uint16_t rest_sec, uint8_t rounds) {
  memset(model, 0, sizeof(*model));
  IntervalModel stored;
  if (!persist_exists(INTERVAL_PERSIST_KEY) ||
      persist_read_data(INTERVAL_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      !valid(&stored)) {
    interval_model_reset(model, work_sec, rest_sec, rounds);
    return false;
  }
  *model = stored;
  interval_model_reconcile(model, time(NULL));
  return true;
}

bool interval_model_save(const IntervalModel *model) {
  return persist_write_data(INTERVAL_PERSIST_KEY, model, sizeof(*model)) == (int)sizeof(*model);
}

static bool start_phase(IntervalModel *model, IntervalState state, int32_t duration_sec,
                        int64_t end_epoch, time_t now) {
  if (duration_sec <= 0) return false;
  model->version = INTERVAL_SCHEMA_VERSION;
  model->state = (uint8_t)state;
  model->duration_sec = duration_sec;
  model->remaining_sec = duration_sec;
  model->end_epoch = end_epoch;
  model->alerted = 0;
  bool armed = schedule_wakeup(model, now);
  interval_model_save(model);
  return armed;
}

bool interval_model_start(IntervalModel *model) {
  time_t now = time(NULL);
  model->work_sec = clamp_u16(model->work_sec, 5, 300);
  model->rest_sec = clamp_u16(model->rest_sec, 5, 180);
  model->total_rounds = clamp_rounds(model->total_rounds);
  model->round = 1;
  return start_phase(model, INTERVAL_WORK_RUNNING, (int32_t)model->work_sec,
                     (int64_t)now + model->work_sec, now);
}

bool interval_model_pause(IntervalModel *model) {
  if (!interval_model_is_running(model)) return false;
  time_t now = time(NULL);
  model->remaining_sec = interval_model_remaining(model, now);
  cancel_wakeup(model);
  if (model->remaining_sec <= 0) {
    interval_model_reconcile(model, now);
    return false;
  }
  model->state = model->state == INTERVAL_WORK_RUNNING ? INTERVAL_WORK_PAUSED : INTERVAL_REST_PAUSED;
  interval_model_save(model);
  return true;
}

bool interval_model_resume(IntervalModel *model) {
  if (!interval_model_is_paused(model) || model->remaining_sec <= 0) return false;
  time_t now = time(NULL);
  model->state = model->state == INTERVAL_WORK_PAUSED ? INTERVAL_WORK_RUNNING : INTERVAL_REST_RUNNING;
  model->end_epoch = (int64_t)now + model->remaining_sec;
  bool armed = schedule_wakeup(model, now);
  interval_model_save(model);
  return armed;
}

IntervalEvent interval_model_skip(IntervalModel *model) {
  time_t now = time(NULL);
  if (model->state == INTERVAL_IDLE || model->state == INTERVAL_COMPLETE) {
    interval_model_start(model);
    return INTERVAL_EVT_TO_WORK;
  }
  if (model->state == INTERVAL_WORK_RUNNING || model->state == INTERVAL_WORK_PAUSED) {
    if (model->round >= model->total_rounds) {
      cancel_wakeup(model);
      s_interval_alarm_error[0] = '\0';
      model->state = INTERVAL_COMPLETE;
      model->remaining_sec = 0;
      model->end_epoch = 0;
      model->alerted = 0;
      interval_model_save(model);
      return INTERVAL_EVT_COMPLETE;
    }
    start_phase(model, INTERVAL_REST_RUNNING, (int32_t)model->rest_sec,
                (int64_t)now + model->rest_sec, now);
    return INTERVAL_EVT_TO_REST;
  }
  if (model->round >= model->total_rounds) {
    cancel_wakeup(model);
    s_interval_alarm_error[0] = '\0';
    model->state = INTERVAL_COMPLETE;
    model->remaining_sec = 0;
    model->end_epoch = 0;
    model->alerted = 0;
    interval_model_save(model);
    return INTERVAL_EVT_COMPLETE;
  }
  model->round++;
  start_phase(model, INTERVAL_WORK_RUNNING, (int32_t)model->work_sec,
              (int64_t)now + model->work_sec, now);
  return INTERVAL_EVT_TO_WORK;
}

IntervalEvent interval_model_reconcile(IntervalModel *model, time_t now) {
  if (!interval_model_is_running(model)) return INTERVAL_EVT_NONE;
  int64_t now64 = (int64_t)now;
  if (now64 < model->end_epoch) {
    int64_t rem = model->end_epoch - now64;
    model->remaining_sec = rem > model->duration_sec ? model->duration_sec : (int32_t)rem;
    return INTERVAL_EVT_NONE;
  }
  IntervalEvent last_evt = INTERVAL_EVT_NONE;
  // Advance cleanly across 1 or more elapsed phases using exact end_epoch arithmetic.
  while (interval_model_is_running(model) && now64 >= model->end_epoch) {
    if (model->state == INTERVAL_WORK_RUNNING) {
      if (model->round >= model->total_rounds) {
        cancel_wakeup(model);
        s_interval_alarm_error[0] = '\0';
        model->state = INTERVAL_COMPLETE;
        model->remaining_sec = 0;
        model->end_epoch = 0;
        model->alerted = 0;
        interval_model_save(model);
        return INTERVAL_EVT_COMPLETE;
      }
      model->state = INTERVAL_REST_RUNNING;
      model->duration_sec = (int32_t)model->rest_sec;
      model->end_epoch += model->rest_sec;
      last_evt = INTERVAL_EVT_TO_REST;
    } else {
      if (model->round >= model->total_rounds) {
        cancel_wakeup(model);
        s_interval_alarm_error[0] = '\0';
        model->state = INTERVAL_COMPLETE;
        model->remaining_sec = 0;
        model->end_epoch = 0;
        model->alerted = 0;
        interval_model_save(model);
        return INTERVAL_EVT_COMPLETE;
      }
      model->round++;
      model->state = INTERVAL_WORK_RUNNING;
      model->duration_sec = (int32_t)model->work_sec;
      model->end_epoch += model->work_sec;
      last_evt = INTERVAL_EVT_TO_WORK;
    }
  }
  int64_t rem = model->end_epoch - now64;
  model->remaining_sec = rem > model->duration_sec ? model->duration_sec : (int32_t)rem;
  model->alerted = 0;
  schedule_wakeup(model, now);
  interval_model_save(model);
  return last_evt;
}

bool interval_model_handle_wakeup(IntervalModel *model, WakeupId id, int32_t cookie,
                                  IntervalEvent *evt_out) {
  if (evt_out) *evt_out = INTERVAL_EVT_NONE;
  if (cookie != FLIP_INTERVAL_WAKE_COOKIE || !interval_model_is_running(model) ||
      !model->alarm_armed || id != model->wakeup_id) {
    return false;
  }
  IntervalEvent evt = interval_model_reconcile(model, (time_t)model->end_epoch);
  if (evt_out) *evt_out = evt;
  return evt != INTERVAL_EVT_NONE;
}

int32_t interval_model_remaining(const IntervalModel *model, time_t now) {
  if (interval_model_is_running(model)) {
    int64_t rem = model->end_epoch - (int64_t)now;
    if (rem <= 0) return 0;
    return rem > model->duration_sec ? model->duration_sec : (int32_t)rem;
  }
  if (model->state == INTERVAL_COMPLETE) return 0;
  return model->remaining_sec;
}

void interval_model_mark_alerted(IntervalModel *model) {
  if (model->alerted) return;
  model->alerted = 1;
  interval_model_save(model);
}

const char *interval_model_alarm_error(void) {
  return s_interval_alarm_error;
}
