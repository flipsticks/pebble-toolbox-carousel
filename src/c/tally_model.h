#pragma once

#include <pebble.h>

#define TALLY_SLOT_COUNT 3
#define TALLY_MAX_VALUE 9999

typedef struct {
  uint16_t version;
  uint8_t active;
  uint8_t reserved;
  int32_t counts[TALLY_SLOT_COUNT];
} TallyModel;

void tally_model_reset_all(TallyModel *model);
bool tally_model_load(TallyModel *model);
bool tally_model_save(const TallyModel *model);
bool tally_model_increment(TallyModel *model);
bool tally_model_decrement(TallyModel *model);
void tally_model_reset_active(TallyModel *model);
void tally_model_next_slot(TallyModel *model);
int32_t tally_model_total(const TallyModel *model);
