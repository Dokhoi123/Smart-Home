/**
 * @file Log.cpp
 * @brief Logging initialization and per-tag level configuration
 *
 * Edit the tag_levels[] table below to add/remove/change
 * log levels for each module in the system.
 */

#include "Log.h"

/* ---- Per-Tag Log Level Configuration ---- */
/*
 * Add your module tags here.
 * During development, set tags to DEBUG or VERBOSE.
 * For release, set everything to ERROR or NONE.
 */
typedef struct {
  const char *tag;
  esp_log_level_t level;
} log_tag_config_t;

static const log_tag_config_t tag_levels[] = {
    /* Tag             Level               Description          */
    /* ---------------------------------------------------------*/
    {"*", ESP_LOG_WARN}, /* Global default (Ẩn rác hệ thống IDF) */

    /* Ứng dụng chính (Để INFO để theo dõi trạng thái chung) */
    {"MAIN", ESP_LOG_DEBUG},
    {"ALARM", ESP_LOG_DEBUG},
    {"CONTROL", ESP_LOG_INFO},
    {"ACCESS", ESP_LOG_INFO},
    {"NVS", ESP_LOG_INFO},

    /* Cloud & Stream (Để INFO để xem kết nối, DEBUG nếu muốn xem Push Sensor)
     */
    {"CLOUD_TASK", ESP_LOG_DEBUG},
    {"STREAM_USERS", ESP_LOG_INFO},
    {"STREAM_PWD", ESP_LOG_INFO},
    {"STREAM_CTRL", ESP_LOG_DEBUG},
    {"CLOUD", ESP_LOG_DEBUG}, /* HTTP Patch */
    {"WIFI", ESP_LOG_WARN},   /* Ẩn bớt log WiFi, chỉ hiện Warning/Error */

    /* Drivers (Để WARN hoặc ERROR để tắt bớt log quét định kỳ, bật DEBUG khi
       sửa lỗi) */
    {"DHT11", ESP_LOG_WARN},
    {"MQ2", ESP_LOG_DEBUG},
    {"KEYPAD", ESP_LOG_WARN},
    {"KEYPAD_HW", ESP_LOG_DEBUG},
    {"SERVO", ESP_LOG_WARN},
    {"SENSOR", ESP_LOG_DEBUG}, /* SensorTask */
    {"RFID", ESP_LOG_DEBUG},
};

#define TAG_LEVELS_COUNT (sizeof(tag_levels) / sizeof(tag_levels[0]))

/* ---- Public API ---- */
void log_init(void) {
  for (size_t i = 0; i < TAG_LEVELS_COUNT; i++) {
    esp_log_level_set(tag_levels[i].tag, tag_levels[i].level);
  }
}
