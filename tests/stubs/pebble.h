#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

typedef int AppLogLevel;
#define APP_LOG_LEVEL_ERROR 1
#define APP_LOG_LEVEL_INFO 2
#define APP_LOG(level, format, ...) ((void)0)

void time_ms(time_t *seconds, uint16_t *milliseconds);
bool persist_exists(uint32_t key);
int persist_get_size(uint32_t key);
int persist_read_data(uint32_t key, void *buffer, size_t size);
int persist_write_data(uint32_t key, const void *buffer, size_t size);

typedef int32_t WakeupId;
WakeupId wakeup_schedule(time_t timestamp, int32_t cookie, bool notify_if_missed);
void wakeup_cancel(WakeupId wakeup_id);
