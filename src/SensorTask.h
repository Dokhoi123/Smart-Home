/**
 * @file SensorTask.h
 * @brief Class Task đọc dữ liệu DHT11 và MQ2, đẩy vào Queue.
 *
 * Phần cứng được khởi tạo BÊN NGOÀI (trong app_main).
 */

#ifndef SENSOR_TASK_H
#define SENSOR_TASK_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"

#include "DHT11.h"
#include "MQ2.h"

class SensorTask {
public:
  /**
   * @brief Khởi tạo SensorTask với các driver đã init sẵn.
   * @param dht        Reference tới DHT11 driver (đã gọi begin())
   * @param mq2        Reference tới MQ2 driver (đã gọi begin())
   * @param queue      Handle của sensorQueue
   * @param alarmEvent Handle của EventGroup để thông báo AlarmTask
   */
  SensorTask(DHT11 &dht, MQ2 &mq2, QueueHandle_t queue,
             EventGroupHandle_t alarmEvent);
  void start();

private:
  static void taskFunc(void *pvParameters);
  void run();

  DHT11 &_dht;
  MQ2 &_mq2;
  QueueHandle_t _queue;
  EventGroupHandle_t _alarmEvent;

  static constexpr float GAS_THRESHOLD       = 200.0f;
  static constexpr TickType_t MQ2_INTERVAL   = pdMS_TO_TICKS(5000);
  static constexpr TickType_t DHT11_INTERVAL = pdMS_TO_TICKS(10000);
};

#endif // SENSOR_TASK_H
