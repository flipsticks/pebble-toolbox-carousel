#include "metronome_model.h"

#include <string.h>

#define METRONOME_SCHEMA_VERSION 1
#define METRONOME_PERSIST_KEY 440

typedef struct {
  uint16_t version;
  uint8_t bpm;
  uint8_t mode;
} MetronomePersist;

static uint8_t clamp_bpm(int32_t bpm) {
  if (bpm < METRONOME_MIN_BPM) return METRONOME_MIN_BPM;
  if (bpm > METRONOME_MAX_BPM) return METRONOME_MAX_BPM;
  return (uint8_t)bpm;
}

static uint8_t clamp_mode(uint8_t mode) {
  return mode <= METRO_AUDIO_VIBE ? mode : METRO_AUDIO_BOTH;
}

void metronome_model_reset(MetronomeModel *model, uint8_t default_bpm, uint8_t default_mode) {
  memset(model, 0, sizeof(*model));
  model->version = METRONOME_SCHEMA_VERSION;
  model->bpm = clamp_bpm(default_bpm);
  model->mode = clamp_mode(default_mode);
  model->running = 0;
  model->beat = 0;
}

bool metronome_model_load(MetronomeModel *model, uint8_t default_bpm, uint8_t default_mode) {
  metronome_model_reset(model, default_bpm, default_mode);
  MetronomePersist stored;
  if (!persist_exists(METRONOME_PERSIST_KEY) ||
      persist_read_data(METRONOME_PERSIST_KEY, &stored, sizeof(stored)) != (int)sizeof(stored) ||
      stored.version != METRONOME_SCHEMA_VERSION ||
      stored.bpm < METRONOME_MIN_BPM || stored.bpm > METRONOME_MAX_BPM ||
      stored.mode > METRO_AUDIO_VIBE) {
    return false;
  }
  model->bpm = stored.bpm;
  model->mode = stored.mode;
  return true;
}

bool metronome_model_save(const MetronomeModel *model) {
  MetronomePersist stored = {
      .version = METRONOME_SCHEMA_VERSION,
      .bpm = clamp_bpm(model->bpm),
      .mode = clamp_mode(model->mode),
  };
  return persist_write_data(METRONOME_PERSIST_KEY, &stored, sizeof(stored)) == (int)sizeof(stored);
}

uint32_t metronome_model_interval_ms(uint8_t bpm) {
  uint8_t safe = clamp_bpm(bpm);
  return (uint32_t)((60000u + safe / 2u) / safe);
}

bool metronome_model_adjust_bpm(MetronomeModel *model, int16_t delta) {
  uint8_t next = clamp_bpm((int32_t)model->bpm + delta);
  if (next == model->bpm) return false;
  model->bpm = next;
  metronome_model_save(model);
  return true;
}

void metronome_model_cycle_mode(MetronomeModel *model) {
  model->mode = (uint8_t)((model->mode + 1u) % 3u);
  metronome_model_save(model);
}

bool metronome_model_step_beat(MetronomeModel *model) {
  model->beat = (uint8_t)((model->beat + 1u) % METRONOME_BEATS_PER_BAR);
  return model->beat == 0;
}

const char *metronome_model_mode_label(uint8_t mode) {
  switch (mode) {
    case METRO_AUDIO_SPEAKER: return "SPKR ONLY";
    case METRO_AUDIO_VIBE: return "VIBE ONLY";
    case METRO_AUDIO_BOTH:
    default: return "SPKR+VIBE";
  }
}
