/**
 * @file WiFiManager.h
 * @brief Class quản lý kết nối WiFi Station cho ESP32.
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_event_base.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <stdint.h>

#define WIFI_CONNECTED_BIT BIT0

class WiFiManager {
public:
  WiFiManager();

  /**
   * @brief Khởi tạo và kết nối WiFi Station.
   * @param ssid     Tên WiFi
   * @param password Mật khẩu WiFi
   */
  void connect(const char *ssid, const char *password);

  /**
   * @brief Chờ đến khi WiFi kết nối thành công (blocking).
   * @param timeout_ms Thời gian chờ tối đa. 0 = chờ vĩnh viễn.
   * @return true nếu đã kết nối.
   */
  bool waitConnected(uint32_t timeout_ms = 0);

  /**
   * @brief Kiểm tra trạng thái kết nối hiện tại.
   */
  bool isConnected() const;

  /** Event group handle (public để các task khác có thể chờ) */
  EventGroupHandle_t getEventGroup() const;

private:
  EventGroupHandle_t _eventGroup;
  int _retryCount;

  static constexpr int MAX_RETRY = 5;

  static void eventHandler(void *arg, esp_event_base_t event_base,
                           int32_t event_id, void *event_data);
};

#endif // WIFI_MANAGER_H
