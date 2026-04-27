/**
 * @file AlarmTask.cpp
 * @brief Task báo động an toàn – xử lý ngay khi gas vượt ngưỡng.
 *
 * Cơ chế hoạt động:
 *   - SensorTask đọc MQ2, nếu vượt ngưỡng → xEventGroupSetBits(ALARM_GAS_BIT)
 *   - AlarmTask (priority 5) lập tức được đánh thức bởi FreeRTOS scheduler
 *   - Bật còi + mở servo + bật quạt NGAY LẬP TỨC
 *   - Khi gas trở về an toàn → SensorTask set ALARM_CLEAR_BIT → tắt báo động
 */

#include "AlarmTask.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

static const char *TAG = "ALARM";

/* ---- Constructor ---- */

AlarmTask::AlarmTask(EventGroupHandle_t eventGroup, Servo &servo,
                     gpio_num_t buzzerPin, gpio_num_t fanPin)
    : _eventGroup(eventGroup),
      _servo(servo),
      _buzzerPin(buzzerPin),
      _fanPin(fanPin),
      _alarming(false) {}

/* ---- Task Lifecycle ---- */

void AlarmTask::start() {
  xTaskCreatePinnedToCore(taskFunc, "Alarm_Task", TASK_STACK_SIZE, this,
                          TASK_PRIORITY, NULL,
                          0); /* Core 0: không tranh CPU với sensor */
}

void AlarmTask::taskFunc(void *pvParameters) {
  static_cast<AlarmTask *>(pvParameters)->run();
}

void AlarmTask::run() {
  ESP_LOGD(TAG, "Task started (priority %d). Buzzer=GPIO%d",
           TASK_PRIORITY, _buzzerPin);

  for (;;) {
    /*
     * Chờ bất kỳ event nào (GAS hoặc CLEAR).
     * xEventGroupWaitBits sẽ BLOCK task này cho đến khi có event,
     * tiêu tốn 0% CPU trong lúc chờ.
     */
    EventBits_t bits = xEventGroupWaitBits(
        _eventGroup, ALARM_GAS_BIT | ALARM_CLEAR_BIT, /* Bits cần theo dõi */
        pdTRUE,       /* Tự xóa bit sau khi nhận */
        pdFALSE,      /* OR: chỉ cần 1 bit */
        portMAX_DELAY /* Chờ vô hạn */
    );

    if (bits & ALARM_GAS_BIT) {
      if (!_alarming) {
        ESP_LOGE(TAG, "⚠️  GAS DETECTED! Activating emergency response...");
        activateAlarm();
      }
    }

    if (bits & ALARM_CLEAR_BIT) {
      if (_alarming) {
        ESP_LOGI(TAG, "✅ Gas level safe. Deactivating alarm.");
        deactivateAlarm();
      }
    }
  }
}

/* ---- Điều khiển thiết bị ---- */

void AlarmTask::activateAlarm() {
  _alarming = true;

  /* 1. Bật còi báo động */
  gpio_set_level(_buzzerPin, 1);
  ESP_LOGW(TAG, "BUZZER ON");

  /* 2. Mở cửa thoát hiểm */
  _servo.write(DOOR_OPEN_ANGLE);
  ESP_LOGW(TAG, "DOOR OPEN (servo -> %d°)", DOOR_OPEN_ANGLE);

  /* 3. Bật quạt thông gió */
  gpio_set_level(_fanPin, 1);
  ESP_LOGW(TAG, "FAN ON");
}

void AlarmTask::deactivateAlarm() {
  _alarming = false;

  /* 1. Tắt còi */
  gpio_set_level(_buzzerPin, 0);
  ESP_LOGI(TAG, "BUZZER OFF");

  /* 2. Đóng cửa */
  _servo.write(DOOR_CLOSE_ANGLE);
  ESP_LOGI(TAG, "DOOR CLOSE (servo -> %d°)", DOOR_CLOSE_ANGLE);

  /* 3. Tắt quạt */
  gpio_set_level(_fanPin, 0);
  ESP_LOGI(TAG, "FAN OFF");
}
