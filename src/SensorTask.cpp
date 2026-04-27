/**
 * @file SensorTask.cpp
 * @brief Task đọc dữ liệu DHT11 và MQ2, đẩy vào Queue.
 */

#include "SensorTask.h"
#include "AlarmTask.h"
#include "SensorData.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/adc_types.h"

static const char *TAG = "SENSOR";

SensorTask::SensorTask(DHT11 &dht, MQ2 &mq2, QueueHandle_t queue,
                       EventGroupHandle_t alarmEvent)
    : _dht(dht), _mq2(mq2), _queue(queue), _alarmEvent(alarmEvent) {}

void SensorTask::start() {
  xTaskCreatePinnedToCore(taskFunc, "Sensor_Task", 4096, this, 2, NULL, 1);
}

void SensorTask::taskFunc(void *pvParameters) {
  static_cast<SensorTask *>(pvParameters)->run();
}

void SensorTask::run() {
  TickType_t lastMQ2Read = 0;
  TickType_t lastDHT11Read = 0;
  SensorData data;

  ESP_LOGD(TAG, "Task started.");

  for (;;) {
    TickType_t now = xTaskGetTickCount();

    /* --- MQ2: every 1s --- */
    if ((now - lastMQ2Read) >= MQ2_INTERVAL) {
      lastMQ2Read = now;

      data.type = SENSOR_MQ2;
      data.mq2.lpg = _mq2.readLPG();
      data.mq2.co = _mq2.readCO();
      data.mq2.smoke = _mq2.readSmoke();

      ESP_LOGD(TAG, "MQ2 Raw: ADC=%d, Rs=%.2f kOhm, Ratio=%.2f", _mq2.readRaw(),
               _mq2.readRs(), _mq2.getRsRoRatio());
      ESP_LOGD(TAG, "MQ2 PPM: LPG=%.1f, CO=%.1f, Smoke=%.1f", data.mq2.lpg,
               data.mq2.co, data.mq2.smoke);
      if (xQueueSend(_queue, &data, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Queue full, MQ2 data dropped.");
      }

      /* Kiểm tra ngưỡng gas → thông báo AlarmTask */
      bool gasAlert =
          (data.mq2.lpg > GAS_THRESHOLD || data.mq2.co > GAS_THRESHOLD ||
           data.mq2.smoke > GAS_THRESHOLD);

      static bool lastGasState = false;

      if (gasAlert) {
        xEventGroupSetBits(_alarmEvent, ALARM_GAS_BIT);
        if (!lastGasState) {
          ESP_LOGW(TAG, "🚨 GAS DETECTED! (LPG:%.1f, CO:%.1f, Smoke:%.1f)",
                   data.mq2.lpg, data.mq2.co, data.mq2.smoke);
          lastGasState = true;
        } else {
          ESP_LOGD(TAG, "Gas is still high...");
        }
      } else {
        xEventGroupSetBits(_alarmEvent, ALARM_CLEAR_BIT);
        if (lastGasState) {
          ESP_LOGI(TAG, "✅ Gas level returned to normal.");
          lastGasState = false;
        } else {
          ESP_LOGD(TAG, "Gas normal.");
        }
      }
    }

    /* --- DHT11: every 2s --- */
    if ((now - lastDHT11Read) >= DHT11_INTERVAL) {
      lastDHT11Read = now;

      int dht_status = _dht.read();
      if (dht_status == DHT11_OK) {
        data.type = SENSOR_DHT11;
        data.dht11.temperature = _dht.getTemperature();
        data.dht11.humidity = _dht.getHumidity();

        ESP_LOGD(TAG, "DHT11 Measured: T=%.1f C, H=%.1f %%",
                 data.dht11.temperature, data.dht11.humidity);

        if (xQueueSend(_queue, &data, 0) != pdTRUE) {
          ESP_LOGW(TAG, "Queue full, DHT11 data dropped.");
        }
      } else {
        ESP_LOGE(TAG, "Failed to read DHT11, status: %d", dht_status);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
