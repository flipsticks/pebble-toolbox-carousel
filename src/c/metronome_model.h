#pragma once

#include <pebble.h>

#define METRONOME_MIN_BPM 30
#define METRONOME_MAX_BPM 240
#define METRONOME_DEFAULT_BPM 120
#define METRONOME_BEATS_PER_BAR 4

typedef enum {
  METRO_AUDIO_BOTH = 0,
  METRO_AUDIO_SPEAKER = 1,
  METRO_AUDIO_VIBE = 2,
} MetronomeAudioMode;

typedef struct {
  uint16_t version;
  uint8_t bpm;
  uint8_t mode;
  uint8_t running;
  uint8_t beat;
} MetronomeModel;

void metronome_model_reset(MetronomeModel *model, uint8_t default_bpm, uint8_t default_mode);
bool metronome_model_load(MetronomeModel *model, uint8_t default_bpm, uint8_t default_mode);
bool metronome_model_save(const MetronomeModel *model);
uint32_t metronome_model_interval_ms(uint8_t bpm);
bool metronome_model_adjust_bpm(MetronomeModel *model, int16_t delta);
void metronome_model_cycle_mode(MetronomeModel *model);
bool metronome_model_step_beat(MetronomeModel *model);
const char *metronome_model_mode_label(uint8_t mode);
