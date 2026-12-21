#include "tally_model.h"

#include <string.h>

#define TALLY_SCHEMA_VERSION 1
#define TALLY_PERSIST_KEY 410

static bool tally_valid(const TallyModel *model) {
  if (model->version != TALLY_SCHEMA_VERSION || model->active >= TALLY_SLOT_COUNT) {
    return false;
  }
  for (uint8_t i = 0; i < TALLY_SLOT_COUNT; ++i) {
    if (model->counts[i] < 0 || model->counts[i] > TALLY_MAX_VALUE) return false;
  }
  return true;
}

void tally_model_reset_all(TallyModel *model) {
  memset(model, 0, sizeof(*model));
  model->version = TALLY_SCHEMA_VERSION;
}

bool tally_model_load(TallyModel *model) {
  tally_model_reset_all(model);
  TallyModel stored;
  if (!persist_exists(TALLY_PERSIST_KEY) ||
      persist_read_data(TALLY_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      !tally_valid(&stored)) {
    return false;
  }
  *model = stored;
  return true;
}

bool tally_model_save(const TallyModel *model) {
  return persist_write_data(TALLY_PERSIST_KEY, model, sizeof(*model)) == (int)sizeof(*model);
}

bool tally_model_increment(TallyModel *model) {
  if (model->active >= TALLY_SLOT_COUNT) model->active = 0;
  if (model->counts[model->active] >= TALLY_MAX_VALUE) return false;
  model->counts[model->active]++;
  tally_model_save(model);
  return true;
}

bool tally_model_decrement(TallyModel *model) {
  if (model->active >= TALLY_SLOT_COUNT) model->active = 0;
  if (model->counts[model->active] <= 0) return false;
  model->counts[model->active]--;
  tally_model_save(model);
  return true;
}

void tally_model_reset_active(TallyModel *model) {
  if (model->active >= TALLY_SLOT_COUNT) model->active = 0;
  if (model->counts[model->active] == 0) return;
  model->counts[model->active] = 0;
  tally_model_save(model);
}

void tally_model_next_slot(TallyModel *model) {
  model->active = (model->active + 1) % TALLY_SLOT_COUNT;
  tally_model_save(model);
}

int32_t tally_model_total(const TallyModel *model) {
  int32_t total = 0;
  for (uint8_t i = 0; i < TALLY_SLOT_COUNT; ++i) total += model->counts[i];
  return total;
}
