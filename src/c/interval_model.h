#pragma once

#include <pebble.h>

#define FLIP_INTERVAL_WAKE_COOKIE 0x46494E54

typedef enum {
  INTERVAL_IDLE = 0,
  INTERVAL_WORK_RUNNING = 1,
  INTERVAL_WORK_PAUSED = 2,
  INTERVAL_REST_RUNNING = 3,
  INTERVAL_REST_PAUSED = 4,
  INTERVAL_COMPLETE = 5,
} IntervalState;

typedef enum {
  INTERVAL_EVT_NONE = 0,
  INTERVAL_EVT_TO_REST = 1,
  INTERVAL_EVT_TO_WORK = 2,
  INTERVAL_EVT_COMPLETE = 3,
} IntervalEvent;

typedef struct {
  uint16_t version;
  uint8_t state;
  uint8_t round;
  uint8_t total_rounds;
  uint8_t alarm_armed;
  uint16_t work_sec;
  uint16_t rest_sec;
  uint8_t alerted;
  uint8_t pad;
  int32_t duration_sec;
  int32_t remaining_sec;
  int32_t wakeup_id;
  int64_t end_epoch;
} IntervalModel;

void interval_model_reset(IntervalModel *model, uint16_t work_sec, uint16_t rest_sec, uint8_t rounds);
bool interval_model_load(IntervalModel *model, uint16_t work_sec, uint16_t rest_sec, uint8_t rounds);
bool interval_model_save(const IntervalModel *model);
bool interval_model_start(IntervalModel *model);
bool interval_model_pause(IntervalModel *model);
bool interval_model_resume(IntervalModel *model);
IntervalEvent interval_model_skip(IntervalModel *model);
IntervalEvent interval_model_reconcile(IntervalModel *model, time_t now);
bool interval_model_handle_wakeup(IntervalModel *model, WakeupId id, int32_t cookie,
                                  IntervalEvent *evt_out);
int32_t interval_model_remaining(const IntervalModel *model, time_t now);
bool interval_model_is_running(const IntervalModel *model);
bool interval_model_is_paused(const IntervalModel *model);
bool interval_model_is_rest(const IntervalModel *model);
void interval_model_mark_alerted(IntervalModel *model);
const char *interval_model_alarm_error(void);
