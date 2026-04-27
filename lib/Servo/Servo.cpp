/**
 * @file Servo.cpp
 * @brief Servo motor driver implementation using ESP-IDF LEDC PWM.
 */

#include "Servo.h"
#include "esp_log.h"

static const char *TAG = "Servo";

Servo::Servo(gpio_num_t pin, ledc_channel_t channel, ledc_timer_t timer)
    : _pin(pin), _channel(channel), _timer(timer), _angle(0), _minUs(500),
      _maxUs(2500) {}

void Servo::begin() {
  /* Configure LEDC timer: 50Hz, 14-bit resolution */
  ledc_timer_config_t timerCfg = {};
  timerCfg.speed_mode = LEDC_LOW_SPEED_MODE;
  timerCfg.timer_num = _timer;
  timerCfg.duty_resolution = (ledc_timer_bit_t)LEDC_RESOLUTION;
  timerCfg.freq_hz = SERVO_FREQ_HZ;
  timerCfg.clk_cfg = LEDC_AUTO_CLK;

  esp_err_t err = ledc_timer_config(&timerCfg);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "LEDC timer config failed: %s", esp_err_to_name(err));
    return;
  }

  /* Configure LEDC channel */
  ledc_channel_config_t chCfg = {};
  chCfg.speed_mode = LEDC_LOW_SPEED_MODE;
  chCfg.channel = _channel;
  chCfg.timer_sel = _timer;
  chCfg.intr_type = LEDC_INTR_DISABLE;
  chCfg.gpio_num = _pin;
  chCfg.duty = 0;
  chCfg.hpoint = 0;

  err = ledc_channel_config(&chCfg);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "LEDC channel config failed: %s", esp_err_to_name(err));
    return;
  }

  ESP_LOGD(TAG, "Servo initialized on GPIO %d (ch=%d, freq=%luHz)", _pin,
           _channel, SERVO_FREQ_HZ);

  /* Move to 0 degrees initially */
  write(0);
}

void Servo::write(uint8_t angle) {
  if (angle > 180) {
    angle = 180;
  }
  _angle = angle;

  /* Map angle (0~180) to pulse width (minUs~maxUs) */
  uint16_t pulseUs = _minUs + (uint32_t)(_maxUs - _minUs) * angle / 180;
  writeMicroseconds(pulseUs);
}

void Servo::writeMicroseconds(uint16_t us) {
  if (us < _minUs) us = _minUs;
  if (us > _maxUs) us = _maxUs;

  uint32_t duty = usToDuty(us);
  ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, duty);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
}

uint8_t Servo::read() const { return _angle; }

void Servo::setPulseRange(uint16_t minUs, uint16_t maxUs) {
  _minUs = minUs;
  _maxUs = maxUs;
}

uint32_t Servo::usToDuty(uint16_t us) const {
  /* duty = (us / PERIOD_US) * (2^LEDC_RESOLUTION - 1) */
  uint32_t maxDuty = (1 << LEDC_RESOLUTION) - 1;
  return (uint32_t)us * maxDuty / PERIOD_US;
}
