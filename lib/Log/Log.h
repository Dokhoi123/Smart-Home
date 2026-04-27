/**
 * @file Log.h
 * @brief Wrapper around ESP-IDF esp_log.h logging system
 *
 * Usage:
 *   ESP_LOGI(TAG, "Temperature: %.1f", temp);
 *   ESP_LOGW(TAG, "Sensor slow");
 *   ESP_LOGE(TAG, "Read failed: %s", err);
 *   ESP_LOGD(TAG, "Raw: 0x%02X", raw);
 *   ESP_LOGV(TAG, "Entered function");
 *
 * Set compile-time level in platformio.ini:
 *   build_flags = -DCORE_DEBUG_LEVEL=5
 */

#ifndef LOG_H
#define LOG_H

#include "esp_log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Convenience aliases for log levels ---- */
#define LOG_LVL_NONE ESP_LOG_NONE
#define LOG_LVL_ERROR ESP_LOG_ERROR
#define LOG_LVL_WARN ESP_LOG_WARN
#define LOG_LVL_INFO ESP_LOG_INFO
#define LOG_LVL_DEBUG ESP_LOG_DEBUG
#define LOG_LVL_VERBOSE ESP_LOG_VERBOSE

/* ---- Runtime level control ---- */
#define log_set_level(tag, level) esp_log_level_set(tag, level)

/**
 * @brief Initialize logging system with default levels.
 *
 * Call this once in setup() before any ESP_LOGx calls.
 * Configures the global default level and any per-tag overrides
 * defined in Log.cpp.
 */
void log_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LOG_H */
