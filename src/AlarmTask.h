/**
 * @file AlarmTask.h
 * @brief Task báo động an toàn – ưu tiên cao nhất.
 *
 * Lắng nghe EventGroup từ SensorTask. Khi gas vượt ngưỡng:
 *   1. Bật còi (buzzer)
 *   2. Mở cửa (servo → 90°)
 *   3. Bật quạt thông gió
 *
 * Task này hoạt động HOÀN TOÀN OFFLINE, không phụ thuộc WiFi hay Cloud.
 * Phần cứng được khởi tạo BÊN NGOÀI (trong app_main).
 */

#ifndef ALARM_TASK_H
#define ALARM_TASK_H

#include "Servo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"

/* ---- Event Group Bits ---- */
#define ALARM_GAS_BIT     BIT0   /* Gas vượt ngưỡng */
#define ALARM_CLEAR_BIT   BIT1   /* Gas trở về an toàn */

class AlarmTask {
public:
  /**
   * @brief Khởi tạo AlarmTask với các driver đã init sẵn.
   * @param eventGroup EventGroup dùng để nhận tín hiệu từ SensorTask.
   * @param servo      Reference tới Servo driver (đã gọi begin()).
   * @param buzzerPin  GPIO điều khiển còi buzzer (đã init).
   */
  AlarmTask(EventGroupHandle_t eventGroup, Servo &servo,
            gpio_num_t buzzerPin, gpio_num_t fanPin);

  /** @brief Tạo và chạy FreeRTOS task. */
  void start();

  /** @brief Trạng thái hiện tại của hệ thống báo động. */
  bool isAlarming() const { return _alarming; }

private:
  static void taskFunc(void *pvParameters);
  void run();

  /* Điều khiển thiết bị */
  void activateAlarm();
  void deactivateAlarm();

  EventGroupHandle_t _eventGroup;
  Servo &_servo;
  gpio_num_t _buzzerPin;
  gpio_num_t _fanPin;
  bool _alarming;

  static constexpr uint8_t  DOOR_OPEN_ANGLE  = 90;
  static constexpr uint8_t  DOOR_CLOSE_ANGLE = 0;
  static constexpr uint32_t TASK_STACK_SIZE   = 3072;
  static constexpr UBaseType_t TASK_PRIORITY  = 5; /* Cao nhất trong hệ thống */
};

#endif // ALARM_TASK_H
