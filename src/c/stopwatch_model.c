#include "stopwatch_model.h"

#include <limits.h>
#include <string.h>

#define STOPWATCH_SCHEMA_VERSION 2
#define STOPWATCH_HEADER_KEY 200
#define STOPWATCH_LAP_KEY_BASE 220
#define LAPS_PER_CHUNK 56
#define STOPWATCH_CHUNKS 2
#define LAPS_PER_CHUNK_V1 28
#define STOPWATCH_CHUNKS_V1 4
#define LAP_CHUNK_MAGIC 0x4655

typedef struct {
  uint16_t magic;
  uint8_t index;
  uint8_t count;
  uint32_t values[LAPS_PER_CHUNK];
} LapChunk;

typedef struct {
  uint16_t magic;
  uint8_t index;
  uint8_t count;
  int64_t values[LAPS_PER_CHUNK_V1];
} LapChunkV1;

typedef struct {
  uint16_t version;
  uint8_t running;
  uint8_t lap_count;
  int64_t accumulated_ms;
  int64_t started_epoch_ms;
  int64_t current_lap_start_ms;
} StopwatchHeader;

int64_t stopwatch_now_ms(void) {
  time_t sec;
  uint16_t msec;
  time_ms(&sec, &msec);
  return (int64_t)sec * 1000 + msec;
}

void stopwatch_model_reset(StopwatchModel *model) {
  memset(model, 0, sizeof(*model));
  model->version = STOPWATCH_SCHEMA_VERSION;
}

static bool header_valid(const StopwatchHeader *header) {
  return (header->version == STOPWATCH_SCHEMA_VERSION || header->version == 1) &&
         header->running <= 1 &&
         header->lap_count <= STOPWATCH_MAX_LAPS && header->accumulated_ms >= 0 &&
         header->current_lap_start_ms >= 0 &&
         (header->running ? header->started_epoch_ms > 0 : header->started_epoch_ms == 0) &&
         (header->running || header->current_lap_start_ms <= header->accumulated_ms);
}

bool stopwatch_model_load(StopwatchModel *model) {
  StopwatchHeader header;
  stopwatch_model_reset(model);
  if (!persist_exists(STOPWATCH_HEADER_KEY) ||
      persist_read_data(STOPWATCH_HEADER_KEY, &header, sizeof(header)) != (int)sizeof(header) ||
      !header_valid(&header)) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Stopwatch persistence missing or invalid; reset");
    return false;
  }
  model->version = STOPWATCH_SCHEMA_VERSION;
  model->running = header.running;
  model->lap_count = header.lap_count;
  model->accumulated_ms = header.accumulated_ms;
  model->started_epoch_ms = header.started_epoch_ms;
  model->current_lap_start_ms = header.current_lap_start_ms;
  APP_LOG(APP_LOG_LEVEL_INFO, "Stopwatch restored running=%u laps=%u elapsed=%ld",
          model->running, model->lap_count, (long)model->accumulated_ms);
  uint8_t loaded = 0;
  if (header.version == 1) {
    for (uint8_t i = 0; i < STOPWATCH_CHUNKS_V1 && loaded < model->lap_count; ++i) {
      LapChunkV1 chunk;
      if (persist_read_data(STOPWATCH_LAP_KEY_BASE + i, &chunk, sizeof(chunk)) !=
              (int)sizeof(chunk) || chunk.magic != LAP_CHUNK_MAGIC || chunk.index != i ||
          chunk.count > LAPS_PER_CHUNK_V1 || loaded + chunk.count > model->lap_count) {
        APP_LOG(APP_LOG_LEVEL_ERROR, "Invalid v1 stopwatch lap chunk %u; reset", i);
        stopwatch_model_reset(model);
        return false;
      }
      for (uint8_t j = 0; j < chunk.count; ++j) {
        if (chunk.values[j] < 0) {
          stopwatch_model_reset(model);
          return false;
        }
        model->laps[loaded++] = chunk.values[j] > (int64_t)UINT32_MAX
                                    ? UINT32_MAX
                                    : (uint32_t)chunk.values[j];
      }
    }
  } else {
    for (uint8_t i = 0; i < STOPWATCH_CHUNKS && loaded < model->lap_count; ++i) {
      LapChunk chunk;
      if (persist_read_data(STOPWATCH_LAP_KEY_BASE + i, &chunk, sizeof(chunk)) !=
              (int)sizeof(chunk) || chunk.magic != LAP_CHUNK_MAGIC || chunk.index != i ||
          chunk.count > LAPS_PER_CHUNK || loaded + chunk.count > model->lap_count) {
        APP_LOG(APP_LOG_LEVEL_ERROR, "Invalid stopwatch lap chunk %u; reset", i);
        stopwatch_model_reset(model);
        return false;
      }
      for (uint8_t j = 0; j < chunk.count; ++j) {
        model->laps[loaded++] = chunk.values[j];
      }
    }
  }
  if (loaded != model->lap_count) {
    stopwatch_model_reset(model);
    return false;
  }
  return true;
}

static bool save_header(const StopwatchModel *model) {
  StopwatchHeader header = {
      .version = STOPWATCH_SCHEMA_VERSION,
      .running = model->running,
      .lap_count = model->lap_count,
      .accumulated_ms = model->accumulated_ms,
      .started_epoch_ms = model->started_epoch_ms,
      .current_lap_start_ms = model->current_lap_start_ms,
  };
  if (persist_write_data(STOPWATCH_HEADER_KEY, &header, sizeof(header)) != (int)sizeof(header)) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Stopwatch header write failed");
    return false;
  }
  return true;
}

bool stopwatch_model_save(const StopwatchModel *model) {
  if (!save_header(model)) return false;
  uint8_t written = 0;
  for (uint8_t i = 0; i < STOPWATCH_CHUNKS && written < model->lap_count; ++i) {
    LapChunk chunk = {.magic = LAP_CHUNK_MAGIC, .index = i, .count = 0};
    while (chunk.count < LAPS_PER_CHUNK && written < model->lap_count) {
      chunk.values[chunk.count++] = model->laps[written++];
    }
    if (persist_write_data(STOPWATCH_LAP_KEY_BASE + i, &chunk, sizeof(chunk)) !=
        (int)sizeof(chunk)) {
      return false;
    }
  }
  return written == model->lap_count;
}

int64_t stopwatch_model_elapsed(const StopwatchModel *model, int64_t now_ms) {
  if (!model->running) return model->accumulated_ms;
  int64_t delta = now_ms - model->started_epoch_ms;
  int64_t elapsed = model->accumulated_ms + (delta > 0 ? delta : 0);
  // A clock correction after a lap must not produce an invalid paused record.
  return elapsed < model->current_lap_start_ms ? model->current_lap_start_ms : elapsed;
}

void stopwatch_model_toggle(StopwatchModel *model, int64_t now_ms) {
  if (model->running) {
    model->accumulated_ms = stopwatch_model_elapsed(model, now_ms);
    model->started_epoch_ms = 0;
    model->running = 0;
  } else {
    model->started_epoch_ms = now_ms > 0 ? now_ms : 1;
    model->running = 1;
  }
  save_header(model);
}

void stopwatch_model_lap(StopwatchModel *model, int64_t now_ms) {
  if (!model->running) return;
  int64_t elapsed = stopwatch_model_elapsed(model, now_ms);
  int64_t lap = elapsed - model->current_lap_start_ms;
  // Emulator/device clock corrections must never create a negative lap or corrupt persistence.
  if (lap < 0) lap = 0;
  if (lap > (int64_t)UINT32_MAX) lap = (int64_t)UINT32_MAX;
  if (model->lap_count == STOPWATCH_MAX_LAPS) {
    memmove(&model->laps[0], &model->laps[1],
            sizeof(model->laps[0]) * (STOPWATCH_MAX_LAPS - 1));
    model->lap_count--;
  }
  model->laps[model->lap_count++] = (uint32_t)lap;
  if (elapsed > model->current_lap_start_ms) model->current_lap_start_ms = elapsed;
  stopwatch_model_save(model);
}
