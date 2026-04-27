/**
 * @file CloudTask.h
 * @brief Class Task đọc dữ liệu từ Queue và đẩy lên Firebase RTDB.
 */

#ifndef CLOUD_TASK_H
#define CLOUD_TASK_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "AlarmTask.h"
#include "FlashStorage.h"
#include "WiFiManager.h"
#include "cloud.h"
#include "driver/gpio.h"

class CloudTask {
public:
  /**
   * @param firebaseUrl URL gốc Firebase RTDB
   * @param sensorQueue Handle của sensorQueue
   * @param lightPin    Chân GPIO điều khiển đèn
   * @param fanPin      Chân GPIO điều khiển quạt
   * @param wifi        Reference tới WiFiManager (để chờ kết nối)
   * @param storage     Reference tới FlashStorage để lưu UUID và PIN
   * @param alarmTask   Reference tới AlarmTask để xử lý logic khóa còi/quạt
   */
  CloudTask(const char *firebaseUrl, QueueHandle_t sensorQueue,
            gpio_num_t lightPin, gpio_num_t fanPin, WiFiManager &wifi,
            FlashStorage &storage, AlarmTask &alarmTask);
  void start();

private:
  // Task đẩy dữ liệu Sensor lên Firebase
  static void taskFunc(void *pvParameters);
  void run();

  // Task Master Stream lắng nghe toàn bộ Database
  static void streamMasterTaskFunc(void *pvParameters);
  void streamMasterRun();

  // Các handler xử lý từng node dữ liệu
  void handleUsersChange(const std::string &path, cJSON *data);
  void handlePasswordsChange(const std::string &path, cJSON *data);
  void handleControlsChange(const std::string &path, cJSON *data);

  Cloud _cloud;
  QueueHandle_t _sensorQueue;
  gpio_num_t _lightPin;
  gpio_num_t _fanPin;
  WiFiManager &_wifi;
  FlashStorage &_storage;
  AlarmTask &_alarmTask;
  std::string _firebaseUrl;

  static constexpr float GAS_THRESHOLD = 50.0f;
};

#endif // CLOUD_TASK_H