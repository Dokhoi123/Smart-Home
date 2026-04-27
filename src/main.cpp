/**
 * @file main.cpp
 * @brief SmartHome Sensor Node - Entry point.
 *
 * Khởi tạo phần cứng, kết nối WiFi, rồi start các Task class.
 */

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "hal/adc_types.h"

/* ---- Hardware Drivers ---- */
#include "DHT11.h"
#include "FlashStorage.h"
#include "Keypad.h"
#include "Log.h"
#include "MQ2.h"
#include "RFID.h"
#include "Servo.h"

/* ---- Task Classes ---- */
#include "AccessTask.h"
#include "AlarmTask.h"
#include "CloudTask.h"
#include "SensorData.h"
#include "SensorTask.h"
#include "WiFiManager.h"

/* ================= Pin Configuration ================= */

#define RFID_SS_PIN GPIO_NUM_5
#define RFID_RST_PIN GPIO_NUM_NC  /* RST nối 3.3V trực tiếp, không dùng GPIO */
#define RFID_MOSI_PIN GPIO_NUM_21 /* Remap MOSI từ GPIO23 sang GPIO21 */

#define SERVO_PIN GPIO_NUM_17

static const gpio_num_t KEYPAD_ROW_PINS[4] = {GPIO_NUM_32, GPIO_NUM_33,
                                              GPIO_NUM_25, GPIO_NUM_26};
static const gpio_num_t KEYPAD_COL_PINS[4] = {GPIO_NUM_27, GPIO_NUM_14,
                                              GPIO_NUM_12, GPIO_NUM_13};

#define BUZZER_PIN GPIO_NUM_15

#define FAN_PIN GPIO_NUM_17
#define LIGHT_PIN GPIO_NUM_2

#define DHT11_PIN 4
#define MQ2_ANALOG_CHANNEL ADC_CHANNEL_6 // GPIO34 is ADC1_CH6
#define MQ2_DIGITAL_PIN 35

/* ================= WiFi Configuration ================= */
#define WIFI_SSID "DoTamKhoi"
#define WIFI_PASS "Bon:123456"

/* ================= Firebase Configuration ================= */
#define FIREBASE_URL "https://iot-smart-home-78a98-default-rtdb.firebaseio.com" 

/* ================= Globals ================= */
static const char *TAG_MAIN = "MAIN";

#define SENSOR_QUEUE_SIZE 10
static QueueHandle_t sensorQueue = NULL;
static EventGroupHandle_t alarmEvent = NULL;

/* ---- Storage & Network ---- */
static FlashStorage storage;
static WiFiManager wifi;

/* ---- Hardware Instances ---- */
static RFID rfid((uint8_t)RFID_SS_PIN, (uint8_t)RFID_RST_PIN,
                 (uint8_t)RFID_MOSI_PIN);
static Keypad keypad((const uint8_t *)KEYPAD_ROW_PINS,
                     (const uint8_t *)KEYPAD_COL_PINS);
static Servo servo(SERVO_PIN);
static DHT11 dht(DHT11_PIN);
static MQ2 mq2(MQ2_ANALOG_CHANNEL, MQ2_DIGITAL_PIN);

/* ================= Entry Point ================= */
extern "C" void app_main() {
  vTaskDelay(1000 / portTICK_PERIOD_MS);

  /* Init logging */
  log_init();
  ESP_LOGI(TAG_MAIN, "=== SmartHome Sensor Node ===");

  /* Initialize NVS */
  if (storage.begin()) {
    ESP_LOGI(TAG_MAIN, "NVS Storage init SUCCESS");
  } else {
    ESP_LOGE(TAG_MAIN, "NVS Storage init FAILED");
  }

  /* Create OS Primitives */
  sensorQueue = xQueueCreate(SENSOR_QUEUE_SIZE, sizeof(SensorData));
  if (sensorQueue == NULL) {
    ESP_LOGE(TAG_MAIN, "Failed to create sensor queue!");
  }

  alarmEvent = xEventGroupCreate();
  if (alarmEvent == NULL) {
    ESP_LOGE(TAG_MAIN, "Failed to create alarm event group!");
  }

  /* Initialize Hardware */
  ESP_LOGI(TAG_MAIN, "Khởi tạo Hardware...");

  if (!rfid.begin()) {
    ESP_LOGE(TAG_MAIN, "RFID init FAILED!");
  } else {
    ESP_LOGI(TAG_MAIN, "RFID init OK");
  }

  keypad.begin();
  ESP_LOGI(TAG_MAIN, "Keypad init OK");

  servo.begin();
  servo.setPulseRange(500, 2800);
  servo.write(0); // DOOR_CLOSE_ANGLE
  ESP_LOGI(TAG_MAIN, "Servo init OK");

  dht.begin();
  ESP_LOGI(TAG_MAIN, "DHT11 init OK");

  mq2.begin(3000);
  ESP_LOGI(TAG_MAIN, "MQ2 init OK");

  /* Init GPIO Out (Buzzer, Fan, Light) */
  esp_err_t err = gpio_reset_pin(BUZZER_PIN);
  if (err == ESP_OK) {
    gpio_set_direction(BUZZER_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(BUZZER_PIN, 0);
  } else {
    ESP_LOGE(TAG_MAIN, "Buzzer init FAILED");
  }

  err = gpio_reset_pin(FAN_PIN);
  if (err == ESP_OK) {
    gpio_set_direction(FAN_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(FAN_PIN, 0);
  } else {
    ESP_LOGE(TAG_MAIN, "Fan init FAILED");
  }

  err = gpio_reset_pin(LIGHT_PIN);
  if (err == ESP_OK) {
    gpio_set_direction(LIGHT_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LIGHT_PIN, 0);
  } else {
    ESP_LOGE(TAG_MAIN, "Light init FAILED");
  }

  ESP_LOGI(TAG_MAIN, "Output GPIO init OK");

  /* Connect WiFi */
  wifi.connect(WIFI_SSID, WIFI_PASS);

  /* ---- Tạo và khởi chạy các Task ---- */
  ESP_LOGI(TAG_MAIN, "Khởi tạo Tasks...");
  auto *sensorTask = new SensorTask(dht, mq2, sensorQueue, alarmEvent);
  auto *alarmTask = new AlarmTask(alarmEvent, servo, BUZZER_PIN, FAN_PIN);
  auto *cloudTask = new CloudTask(FIREBASE_URL, sensorQueue, LIGHT_PIN, FAN_PIN,
                                  wifi, storage, *alarmTask);
  auto *accessTask = new AccessTask(rfid, keypad, servo, storage);

  sensorTask->start();
  cloudTask->start();
  alarmTask->start();
  accessTask->start();

  ESP_LOGI(TAG_MAIN, "All tasks started successfully.");
}