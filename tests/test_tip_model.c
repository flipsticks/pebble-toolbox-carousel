#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/tip_model.h"

static uint8_t s_buf[64];
static size_t s_len;

bool persist_exists(uint32_t key) { return key == 460 && s_len > 0; }
int persist_read_data(uint32_t key, void *buf, size_t size) {
  if (key != 460 || size != s_len) return -1;
  memcpy(buf, s_buf, size);
  return (int)size;
}
int persist_write_data(uint32_t key, const void *buf, size_t size) {
  if (key != 460 || size > sizeof(s_buf)) return -1;
  memcpy(s_buf, buf, size);
  s_len = size;
  return (int)size;
}

int main(void) {
  TipModel m;
  assert(!tip_model_load(&m, 15));
  assert(m.bill_cents == 4800 && m.tip_pct == 15 && m.split_count == 2 && m.active_field == TIP_FIELD_BILL);

  // Mockup numbers: $48, 15%, ÷ 2 -> tip $7.20, total $55.20, each $27.60
  assert(tip_model_tip_cents(&m) == 720);
  assert(tip_model_total_cents(&m) == 5520);
  assert(tip_model_per_person_cents(&m) == 2760);

  // Odd-cent rounding: $10.00, 15%, ÷ 3 -> total $11.50 (1150 / 3 = 383.33 -> 383)
  m.bill_cents = 1000;
  m.split_count = 3;
  assert(tip_model_per_person_cents(&m) == 383);
  // $10.00, 10%, ÷ 3 -> total $11.00 (1100 / 3 = 366.66 -> 367)
  m.tip_pct = 10;
  assert(tip_model_per_person_cents(&m) == 367);

  // Field cycling & adjustments (normal + fast)
  m.bill_cents = 4800;
  m.tip_pct = 15;
  m.split_count = 2;
  assert(tip_model_adjust(&m, 1, false) && m.bill_cents == 4900);
  assert(tip_model_adjust(&m, 1, true) && m.bill_cents == 5400);
  m.bill_cents = 100;
  assert(!tip_model_adjust(&m, -1, false));
  m.bill_cents = TIP_MAX_BILL_CENTS;
  assert(!tip_model_adjust(&m, 1, true));

  tip_model_next_field(&m);
  assert(m.active_field == TIP_FIELD_TIP);
  assert(tip_model_adjust(&m, 1, true) && m.tip_pct == 20);
  assert(tip_model_adjust(&m, -1, false) && m.tip_pct == 19);
  m.tip_pct = 0;
  assert(!tip_model_adjust(&m, -1, false));
  m.tip_pct = TIP_MAX_PCT;
  assert(!tip_model_adjust(&m, 1, false));

  tip_model_next_field(&m);
  assert(m.active_field == TIP_FIELD_SPLIT);
  assert(tip_model_adjust(&m, 1, false) && m.split_count == 3);
  m.split_count = 1;
  assert(!tip_model_adjust(&m, -1, false));
  m.split_count = TIP_MAX_SPLIT;
  assert(!tip_model_adjust(&m, 1, false));

  tip_model_next_field(&m);
  assert(m.active_field == TIP_FIELD_BILL);

  // Persist round-trip & corruption reset
  m.bill_cents = 8500;
  m.tip_pct = 18;
  m.split_count = 4;
  assert(tip_model_save(&m));
  TipModel restored;
  assert(tip_model_load(&restored, 15));
  assert(restored.bill_cents == 8500 && restored.tip_pct == 18 && restored.split_count == 4);

  s_buf[0] = 99;
  assert(!tip_model_load(&restored, 12));
  assert(restored.bill_cents == 4800 && restored.tip_pct == 12 && restored.split_count == 2);

  puts("PASS: tip model exact integer cents, rounding, clamping, field cycle, persist");
  return 0;
}
