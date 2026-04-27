/**
 * @file Servo.h
 * @brief C++ Class driver for Servo Motor using ESP-IDF LEDC PWM
 *
 * Standard servo: 50Hz PWM, pulse width 500us ~ 2500us maps to 0 ~ 180 degrees.
 *
 * Usage:
 *   Servo servo(GPIO_NUM_15);
 *   servo.begin();
 *   servo.write(90);          // Move to 90 degrees
 *   servo.writeMicroseconds(1500);  // Move to center
 */

#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>
#include "driver/ledc.h"
#include "driver/gpio.h"

class Servo {
public:
  /**
   * @brief Construct a Servo instance.
   * @param pin GPIO pin connected to the servo signal wire.
   * @param channel LEDC channel to use (default: LEDC_CHANNEL_0).
   * @param timer LEDC timer to use (default: LEDC_TIMER_0).
   */
  Servo(gpio_num_t pin, ledc_channel_t channel = LEDC_CHANNEL_0,
        ledc_timer_t timer = LEDC_TIMER_0);

  /**
   * @brief Initialize LEDC timer and channel for 50Hz PWM output.
   */
  void begin();

  /**
   * @brief Set servo position by angle.
   * @param angle Target angle in degrees (0 ~ 180).
   */
  void write(uint8_t angle);

  /**
   * @brief Set servo position by pulse width.
   * @param us Pulse width in microseconds (typically 500 ~ 2500).
   */
  void writeMicroseconds(uint16_t us);

  /**
   * @brief Get the current angle.
   * @return Last set angle (0 ~ 180).
   */
  uint8_t read() const;

  /**
   * @brief Set the min/max pulse width range for calibration.
   * @param minUs Pulse width for 0 degrees (default: 500us).
   * @param maxUs Pulse width for 180 degrees (default: 2500us).
   */
  void setPulseRange(uint16_t minUs, uint16_t maxUs);

private:
  gpio_num_t    _pin;
  ledc_channel_t _channel;
  ledc_timer_t   _timer;
  uint8_t       _angle;
  uint16_t      _minUs;
  uint16_t      _maxUs;

  static constexpr uint32_t SERVO_FREQ_HZ    = 50;    // 50Hz = 20ms period
  static constexpr uint8_t  LEDC_RESOLUTION  = 14;    // 14-bit: 0 ~ 16383
  static constexpr uint32_t PERIOD_US        = 20000; // 20ms in microseconds

  /**
   * @brief Convert microseconds to LEDC duty value.
   */
  uint32_t usToDuty(uint16_t us) const;
};

#endif /* SERVO_H */
