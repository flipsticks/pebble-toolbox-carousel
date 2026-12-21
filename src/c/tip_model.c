#include "tip_model.h"

#include <string.h>

#define TIP_SCHEMA_VERSION 1
#define TIP_PERSIST_KEY 460
#define TIP_DEFAULT_BILL_CENTS 4800

static uint8_t clamp_pct(int32_t pct) {
  if (pct < 0) return 0;
  if (pct > TIP_MAX_PCT) return TIP_MAX_PCT;
  return (uint8_t)pct;
}

static uint8_t clamp_split(int32_t split) {
  if (split < TIP_MIN_SPLIT) return TIP_MIN_SPLIT;
  if (split > TIP_MAX_SPLIT) return TIP_MAX_SPLIT;
  return (uint8_t)split;
}

static int32_t clamp_bill(int32_t cents) {
  if (cents < TIP_MIN_BILL_CENTS) return TIP_MIN_BILL_CENTS;
  if (cents > TIP_MAX_BILL_CENTS) return TIP_MAX_BILL_CENTS;
  return cents;
}

static bool valid(const TipModel *model) {
  return model->version == TIP_SCHEMA_VERSION &&
         model->bill_cents >= TIP_MIN_BILL_CENTS &&
         model->bill_cents <= TIP_MAX_BILL_CENTS &&
         model->tip_pct <= TIP_MAX_PCT &&
         model->split_count >= TIP_MIN_SPLIT &&
         model->split_count <= TIP_MAX_SPLIT &&
         model->active_field <= TIP_FIELD_SPLIT;
}

void tip_model_reset(TipModel *model, uint8_t default_pct) {
  memset(model, 0, sizeof(*model));
  model->version = TIP_SCHEMA_VERSION;
  model->bill_cents = TIP_DEFAULT_BILL_CENTS;
  model->tip_pct = clamp_pct(default_pct);
  model->split_count = 2;
  model->active_field = TIP_FIELD_BILL;
}

bool tip_model_load(TipModel *model, uint8_t default_pct) {
  tip_model_reset(model, default_pct);
  TipModel stored;
  if (!persist_exists(TIP_PERSIST_KEY) ||
      persist_read_data(TIP_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      !valid(&stored)) {
    return false;
  }
  *model = stored;
  return true;
}

bool tip_model_save(const TipModel *model) {
  return persist_write_data(TIP_PERSIST_KEY, model, sizeof(*model)) == (int)sizeof(*model);
}

bool tip_model_adjust(TipModel *model, int16_t delta, bool fast) {
  if (!delta) return false;
  int32_t dir = delta > 0 ? 1 : -1;
  if (model->active_field == TIP_FIELD_BILL) {
    int32_t step = fast ? 500 : 100;
    int32_t next = clamp_bill(model->bill_cents + dir * step);
    if (next == model->bill_cents) return false;
    model->bill_cents = next;
    return true;
  }
  if (model->active_field == TIP_FIELD_TIP) {
    int32_t step = fast ? 5 : 1;
    uint8_t next = clamp_pct((int32_t)model->tip_pct + dir * step);
    if (next == model->tip_pct) return false;
    model->tip_pct = next;
    return true;
  }
  uint8_t next = clamp_split((int32_t)model->split_count + dir);
  if (next == model->split_count) return false;
  model->split_count = next;
  return true;
}

void tip_model_next_field(TipModel *model) {
  model->active_field = (uint8_t)((model->active_field + 1u) % 3u);
}

int32_t tip_model_tip_cents(const TipModel *model) {
  return (int32_t)(((int64_t)model->bill_cents * model->tip_pct + 50) / 100);
}

int32_t tip_model_total_cents(const TipModel *model) {
  return model->bill_cents + tip_model_tip_cents(model);
}

int32_t tip_model_per_person_cents(const TipModel *model) {
  uint8_t split = model->split_count >= TIP_MIN_SPLIT ? model->split_count : 1;
  int32_t total = tip_model_total_cents(model);
  return (int32_t)(((int64_t)total + split / 2) / split);
}
