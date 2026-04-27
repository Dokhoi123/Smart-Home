/**
 * @file DHT11.cpp
 * @brief C++ Class driver implementation for DHT11 sensor
 *
 * Single-wire protocol timing (from datasheet):
 *
 *   START (MCU -> Sensor):
 *     MCU pulls LOW  >= 18ms
 *     MCU releases HIGH, waits ~30us
 *
 *   RESPONSE (Sensor -> MCU):
 *     Sensor pulls LOW  ~80us
 *     Sensor pulls HIGH ~80us
 *
 *   DATA BIT (Sensor -> MCU) x40:
 *     LOW  ~50us  (bit start)
 *     HIGH ~26-28us => bit '0'
 *     HIGH ~70us    => bit '1'
 *
 *   5 bytes: [Hum_Int][Hum_Dec][Temp_Int][Temp_Dec][Checksum]
 *   Checksum = (byte0 + byte1 + byte2 + byte3) & 0xFF
 */

#include "DHT11.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rom/ets_sys.h"
#include "soc/gpio_reg.h"

static const char *TAG = "DHT11";

/* ---- Đọc GPIO trực tiếp từ thanh ghi (nhanh hơn gpio_get_level rất nhiều) ---- */
static inline int IRAM_ATTR fastRead(uint8_t pin) {
  if (pin < 32) {
    return (REG_READ(GPIO_IN_REG) >> pin) & 1;
  } else {
    return (REG_READ(GPIO_IN1_REG) >> (pin - 32)) & 1;
  }
}

/* ---- Constructor ---- */

DHT11::DHT11(uint8_t pin)
    : _pin(pin), _lastReadTime(0), _temperature(-999.0f), _humidity(-999.0f) {}

/* ---- Public Methods ---- */

void DHT11::begin() {
  gpio_reset_pin((gpio_num_t)_pin);
  /* Dùng Open-Drain: cho phép vừa kéo LOW vừa đọc, không cần đổi direction */
  gpio_set_direction((gpio_num_t)_pin, GPIO_MODE_INPUT_OUTPUT_OD);
  gpio_set_pull_mode((gpio_num_t)_pin, GPIO_PULLUP_ONLY);
  gpio_set_level((gpio_num_t)_pin, 1); // Idle HIGH
}

dht11_err_t DHT11::read() {
  uint8_t raw[5] = {0};

  /* Enforce minimum sampling interval */
  uint32_t now = esp_timer_get_time() / 1000; // ms
  if (_lastReadTime != 0 && (now - _lastReadTime) < MIN_INTERVAL_MS) {
    return DHT11_ERR_NOT_READY;
  }

  ESP_LOGD(TAG, "Reading from GPIO %d...", _pin);

  /* ======== Phase 1: Send START signal ======== */
  /* Kéo LOW >= 18ms (open-drain: set level 0 = kéo LOW) */
  gpio_set_level((gpio_num_t)_pin, 0);
  ets_delay_us(20000); // 20ms

  /* ======== Khóa ngắt + thả chân ======== */
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  portENTER_CRITICAL(&mux);

  /* Thả HIGH (open-drain: set level 1 = thả, pull-up kéo lên) */
  gpio_set_level((gpio_num_t)_pin, 1);
  ets_delay_us(30);

  /* ======== Phase 2: Wait for sensor RESPONSE ======== */
  /* Sensor sẽ kéo LOW ~80us rồi thả HIGH ~80us */

  /* 2a: Chờ sensor kéo xuống LOW */
  if (waitForLevel(0) < 0) {
    portEXIT_CRITICAL(&mux);
    ESP_LOGD(TAG, "Timeout at Phase 2a: waiting for LOW response");
    return DHT11_ERR_TIMEOUT;
  }

  /* 2b: Chờ sensor thả lên HIGH */
  if (waitForLevel(1) < 0) {
    portEXIT_CRITICAL(&mux);
    ESP_LOGD(TAG, "Timeout at Phase 2b: waiting for HIGH after response");
    return DHT11_ERR_TIMEOUT;
  }

  /* ======== Phase 3: Read 40 data bits ======== */
  for (int i = 0; i < DATA_BITS; i++) {
    /* 3a: Chờ bit start (LOW ~50us) kết thúc → chân lên HIGH */
    if (waitForLevel(0) < 0) {
      portEXIT_CRITICAL(&mux);
      ESP_LOGD(TAG, "Timeout at bit %d: waiting for LOW", i);
      return DHT11_ERR_TIMEOUT;
    }

    /* 3b: Chờ phần HIGH của data bit kết thúc, đo thời gian */
    int32_t highUs = waitForLevel(1) ;
    if (highUs < 0) {
      portEXIT_CRITICAL(&mux);
      ESP_LOGD(TAG, "Timeout at bit %d: waiting for HIGH", i);
      return DHT11_ERR_TIMEOUT;
    }

    /* Giải mã: HIGH > 40us → bit '1', ngược lại bit '0' */
    if (highUs > 40) {
      uint8_t byteIdx = i / 8;
      uint8_t bitIdx = 7 - (i % 8); /* MSB first */
      raw[byteIdx] |= (1 << bitIdx);
    }
  }

  portEXIT_CRITICAL(&mux);

  /* ======== Phase 4: Validate checksum ======== */
  uint8_t checksum = (raw[0] + raw[1] + raw[2] + raw[3]) & 0xFF;
  if (checksum != raw[4]) {
    ESP_LOGW(TAG, "Checksum fail: got 0x%02X, expected 0x%02X. Raw: [%d,%d,%d,%d,%d]",
             raw[4], checksum, raw[0], raw[1], raw[2], raw[3], raw[4]);
    return DHT11_ERR_CHECKSUM;
  }

  /* Store results */
  _humidity = raw[0] + raw[1] * 0.1f;
  _temperature = raw[2] + raw[3] * 0.1f;
  _lastReadTime = esp_timer_get_time() / 1000;

  ESP_LOGD(TAG, "OK: temp=%.1f, hum=%.1f", _temperature, _humidity);
  return DHT11_OK;
}

float DHT11::getTemperature() const { return _temperature; }

float DHT11::getHumidity() const { return _humidity; }

const char *DHT11::errToStr(dht11_err_t err) {
  switch (err) {
  case DHT11_OK:
    return "OK";
  case DHT11_ERR_TIMEOUT:
    return "Timeout: Sensor not responding";
  case DHT11_ERR_CHECKSUM:
    return "Checksum mismatch: Data corrupted";
  case DHT11_ERR_NOT_READY:
    return "Not ready: Wait >= 1s between reads";
  default:
    return "Unknown error";
  }
}

/* ---- Private Methods ---- */

int32_t DHT11::waitForLevel(uint8_t level) {
  uint64_t start = esp_timer_get_time();
  while (fastRead(_pin) == level) {
    if ((esp_timer_get_time() - start) > TIMEOUT_US) {
      return -1;
    }
  }
  return (int32_t)(esp_timer_get_time() - start);
}
