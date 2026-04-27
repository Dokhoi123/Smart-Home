/**
 * @file WiFiManager.cpp
 * @brief WiFi Station connection implementation.
 */

#include "WiFiManager.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"

#include <cstring>

static const char *TAG = "WIFI";

/* Biến static lưu con trỏ tới instance hiện tại (dùng cho event handler) */
static WiFiManager *s_instance = nullptr;

WiFiManager::WiFiManager() : _eventGroup(nullptr), _retryCount(0) {}

void WiFiManager::eventHandler(void *arg, esp_event_base_t event_base,
                                int32_t event_id, void *event_data) {
  if (!s_instance) return;

  if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
    esp_wifi_connect();
  } else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_DISCONNECTED) {
    if (s_instance->_retryCount < MAX_RETRY) {
      esp_wifi_connect();
      s_instance->_retryCount++;
      ESP_LOGW(TAG, "Retry connecting... (%d/%d)", s_instance->_retryCount,
               MAX_RETRY);
    } else {
      ESP_LOGE(TAG, "Failed to connect after %d retries", MAX_RETRY);
    }
  } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
    ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
    ESP_LOGI(TAG, "Connected! IP: " IPSTR, IP2STR(&event->ip_info.ip));
    s_instance->_retryCount = 0;
    xEventGroupSetBits(s_instance->_eventGroup, WIFI_CONNECTED_BIT);
  }
}

void WiFiManager::connect(const char *ssid, const char *password) {
  s_instance = this;
  _eventGroup = xEventGroupCreate();

  /* Khởi tạo TCP/IP stack */
  ESP_ERROR_CHECK(esp_netif_init());

  /* Tạo default event loop */
  esp_err_t err = esp_event_loop_create_default();
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    ESP_ERROR_CHECK(err);
  }

  esp_netif_create_default_wifi_sta();

  /* Khởi tạo WiFi driver */
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));

  /* Đăng ký event handler */
  ESP_ERROR_CHECK(esp_event_handler_instance_register(
      WIFI_EVENT, ESP_EVENT_ANY_ID, &eventHandler, NULL, NULL));
  ESP_ERROR_CHECK(esp_event_handler_instance_register(
      IP_EVENT, IP_EVENT_STA_GOT_IP, &eventHandler, NULL, NULL));

  /* Cấu hình SSID + Password */
  wifi_config_t wifi_config = {};
  strncpy((char *)wifi_config.sta.ssid, ssid,
          sizeof(wifi_config.sta.ssid) - 1);
  strncpy((char *)wifi_config.sta.password, password,
          sizeof(wifi_config.sta.password) - 1);
  wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
  ESP_ERROR_CHECK(esp_wifi_start());

  ESP_LOGI(TAG, "WiFi STA initialized. Connecting to \"%s\"...", ssid);
}

bool WiFiManager::waitConnected(uint32_t timeout_ms) {
  if (!_eventGroup) return false;

  TickType_t ticks =
      (timeout_ms == 0) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);

  EventBits_t bits = xEventGroupWaitBits(_eventGroup, WIFI_CONNECTED_BIT,
                                          pdFALSE, pdTRUE, ticks);
  return (bits & WIFI_CONNECTED_BIT) != 0;
}

bool WiFiManager::isConnected() const {
  if (!_eventGroup) return false;
  return (xEventGroupGetBits(_eventGroup) & WIFI_CONNECTED_BIT) != 0;
}

EventGroupHandle_t WiFiManager::getEventGroup() const { return _eventGroup; }
