#pragma once

#include <pebble.h>

#define TIP_MIN_BILL_CENTS 100
#define TIP_MAX_BILL_CENTS 999900
#define TIP_MAX_PCT 30
#define TIP_MIN_SPLIT 1
#define TIP_MAX_SPLIT 20

typedef enum {
  TIP_FIELD_BILL = 0,
  TIP_FIELD_TIP = 1,
  TIP_FIELD_SPLIT = 2,
} TipField;

typedef struct {
  uint16_t version;
  uint8_t tip_pct;
  uint8_t split_count;
  uint8_t active_field;
  uint8_t pad[3];
  int32_t bill_cents;
} TipModel;

void tip_model_reset(TipModel *model, uint8_t default_pct);
bool tip_model_load(TipModel *model, uint8_t default_pct);
bool tip_model_save(const TipModel *model);
bool tip_model_adjust(TipModel *model, int16_t delta, bool fast);
void tip_model_next_field(TipModel *model);
int32_t tip_model_tip_cents(const TipModel *model);
int32_t tip_model_total_cents(const TipModel *model);
int32_t tip_model_per_person_cents(const TipModel *model);
