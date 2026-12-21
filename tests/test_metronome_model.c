#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/c/metronome_model.h"

static uint8_t s_buf[64];
static size_t s_len;

bool persist_exists(uint32_t key) { return key == 440 && s_len > 0; }
int persist_read_data(uint32_t key, void *buf, size_t size) {
  if (key != 440 || size != s_len) return -1;
  memcpy(buf, s_buf, size);
  return (int)size;
}
int persist_write_data(uint32_t key, const void *buf, size_t size) {
  if (key != 440 || size > sizeof(s_buf)) return -1;
  memcpy(s_buf, buf, size);
  s_len = size;
  return (int)size;
}

int main(void) {
  MetronomeModel m;
  metronome_model_reset(&m, 120, METRO_AUDIO_BOTH);
  assert(m.bpm == 120 && m.mode == METRO_AUDIO_BOTH && !m.running && m.beat == 0);
  assert(metronome_model_interval_ms(120) == 500);
  assert(metronome_model_interval_ms(60) == 1000);
  assert(metronome_model_interval_ms(240) == 250);

  assert(metronome_model_adjust_bpm(&m, 200));
  assert(m.bpm == METRONOME_MAX_BPM);
  assert(!metronome_model_adjust_bpm(&m, 5));
  assert(metronome_model_adjust_bpm(&m, -300));
  assert(m.bpm == METRONOME_MIN_BPM);

  metronome_model_cycle_mode(&m);
  assert(m.mode == METRO_AUDIO_SPEAKER);
  assert(strcmp(metronome_model_mode_label(m.mode), "SPKR ONLY") == 0);
  metronome_model_cycle_mode(&m);
  assert(m.mode == METRO_AUDIO_VIBE);
  assert(strcmp(metronome_model_mode_label(m.mode), "VIBE ONLY") == 0);

  assert(!metronome_model_step_beat(&m));
  assert(!metronome_model_step_beat(&m));
  assert(!metronome_model_step_beat(&m));
  assert(metronome_model_step_beat(&m)); // beat wrapped to 0 (downbeat)

  MetronomeModel restored;
  assert(metronome_model_load(&restored, 120, METRO_AUDIO_BOTH));
  assert(restored.bpm == METRONOME_MIN_BPM && restored.mode == METRO_AUDIO_VIBE);

  puts("PASS: metronome model clamping, timing, beat cycle, audio modes, persistence");
  return 0;
}
