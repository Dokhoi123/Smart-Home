/**
 * @file DHT11.h
 * @brief C++ Class driver for DHT11 Temperature & Humidity Sensor
 *
 * Single-wire communication protocol driver for ESP32.
 *
 * Usage:
 *   DHT11 dht(4);        // GPIO4
 *   dht.begin();
 *   dht.read();
 *   float t = dht.getTemperature();
 *   float h = dht.getHumidity();
 */

#ifndef DHT11_H
#define DHT11_H

#include <stdint.h>
#include "driver/gpio.h"

/* ---- Error Codes ---- */
typedef enum {
  DHT11_OK            =  0,  /**< Read successful */
  DHT11_ERR_TIMEOUT   = -1,  /**< Sensor did not respond in time */
  DHT11_ERR_CHECKSUM  = -2,  /**< Data corrupted (checksum mismatch) */
  DHT11_ERR_NOT_READY = -3,  /**< Minimum sampling interval not met */
} dht11_err_t;

class DHT11 {
public:
  /**
   * @brief Construct a DHT11 instance on the specified GPIO pin.
   * @param pin GPIO pin number connected to DHT11 data line.
   */
  explicit DHT11(uint8_t pin);

  /**
   * @brief Initialize the GPIO pin. Call once in setup().
   */
  void begin();

  /**
   * @brief Perform a full read cycle from the sensor.
   *
   * Executes the single-wire handshake, reads 40 bits of data,
   * and verifies the checksum.
   *
   * @note Must wait at least 1 second between successive calls.
   * @return dht11_err_t status code.
   */
  dht11_err_t read();

  /**
   * @brief Get the last successfully read temperature.
   * @return Temperature in degrees Celsius, or -999.0f if no valid read yet.
   */
  float getTemperature() const;

  /**
   * @brief Get the last successfully read humidity.
   * @return Relative humidity in percent, or -999.0f if no valid read yet.
   */
  float getHumidity() const;

  /**
   * @brief Convert an error code to a human-readable string.
   * @param err Error code to convert.
   * @return Null-terminated description string.
   */
  static const char* errToStr(dht11_err_t err);

private:
  uint8_t  _pin;
  uint32_t _lastReadTime;
  float    _temperature;
  float    _humidity;

  static constexpr uint32_t START_SIGNAL_MS  = 20;   /**< Start LOW duration (ms) */
  static constexpr uint32_t TIMEOUT_US       = 1000; /**< Max pulse wait (us)     */
  static constexpr uint32_t MIN_INTERVAL_MS  = 1000; /**< Min between reads (ms)  */
  static constexpr uint8_t  DATA_BITS        = 40;   /**< Total data bits         */

  /**
   * @brief Wait until the pin reaches `level`, or timeout.
   * @return Duration in microseconds spent waiting, -1 on timeout.
   */
  int32_t waitForLevel(uint8_t level);
};

#endif /* DHT11_H */
