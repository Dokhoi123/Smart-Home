/**
 * @file MQ2.cpp
 * @brief C++ Class driver implementation for MQ2 gas sensor
 *
 * Rs calculation:
 *   Vout = ADC_reading / ADC_MAX * VCC
 *   Rs   = RL * (VCC - Vout) / Vout    [kΩ]
 *
 * PPM estimation using datasheet log-log curve regression:
 *   PPM = A * (Rs/Ro) ^ B
 */

#include "MQ2.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>

/* ---- Constructor ---- */

MQ2::MQ2(adc_channel_t analogChannel, int8_t digitalPin)
    : _adc_channel(analogChannel), _adc_handle(NULL), _digitalPin(digitalPin),
      _ro(DEFAULT_RO), _isCalibrated(false) {}

/* ---- Public Methods ---- */

void MQ2::begin(uint32_t warmUpMs) {
  /* Configure analog pin using ADC oneshot */
  adc_oneshot_unit_init_cfg_t init_config = {};
  init_config.unit_id = ADC_UNIT_1;
  init_config.clk_src = (adc_oneshot_clk_src_t)0; // default
  init_config.ulp_mode = ADC_ULP_MODE_DISABLE;

  // Note: If multiple instances use ADC1, new_unit will fail with
  // ESP_ERR_INVALID_STATE. In a real multi-ADC app, the handle should be
  // shared.
  esp_err_t err = adc_oneshot_new_unit(&init_config, &_adc_handle);
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    // Handle error
  }

  adc_oneshot_chan_cfg_t config = {};
  config.bitwidth = ADC_BITWIDTH_12;
  config.atten = ADC_ATTEN_DB_12;
  adc_oneshot_config_channel(_adc_handle, _adc_channel, &config);

  /* Configure optional digital pin */
  if (_digitalPin >= 0) {
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << _digitalPin);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;

    gpio_config(&io_conf);
  }

  /* Warm-up delay */
  if (warmUpMs > 0) {
    vTaskDelay(warmUpMs / portTICK_PERIOD_MS);
  }

  /* Auto-calibrate Ro in assumed clean air */
  calibrate();
}

void MQ2::calibrate(uint16_t samples) {
  float rsSum = 0.0f;

  for (uint16_t i = 0; i < samples; i++) {
    rsSum += readRs();
    vTaskDelay(5 / portTICK_PERIOD_MS);
  }

  float rsAvg = rsSum / samples;

  /*
   * In clean air, the datasheet specifies:
   *   Rs / Ro = 9.8  (for LPG reference)
   * So: Ro = Rs / 9.8
   */
  _ro = rsAvg / 9.8f;
  _isCalibrated = true;
}

void MQ2::setRo(float ro) {
  _ro = ro;
  _isCalibrated = true;
}

float MQ2::readLPG() { return toPPM(getRsRoRatio(), LPG_A, LPG_B); }

float MQ2::readCO() { return toPPM(getRsRoRatio(), CO_A, CO_B); }

float MQ2::readSmoke() { return toPPM(getRsRoRatio(), SMOKE_A, SMOKE_B); }

float MQ2::readH2() { return toPPM(getRsRoRatio(), H2_A, H2_B); }

bool MQ2::isGasDetected() const {
  if (_digitalPin < 0)
    return false;
  /* MQ2 DO pin is active LOW when gas is above threshold */
  return (gpio_get_level((gpio_num_t)_digitalPin) == 0);
}

int MQ2::readRaw() const {
  int raw = 0;
  if (_adc_handle) {
    adc_oneshot_read(_adc_handle, _adc_channel, &raw);
  }
  return raw;
}

float MQ2::getRsRoRatio() { return readRs() / _ro; }

float MQ2::getRo() const { return _ro; }

/* ---- Private Methods ---- */

float MQ2::readRs() {
  int raw = readRaw();
  float vout = (float)raw / (float)ADC_MAX * VCC;

  if (vout >= (VCC - 0.01f))
    return 0.01f; /* Near VCC: very low resistance */
  if (vout <= 0.01f)
    return RL * 1000.0f; /* Near GND: very high resistance */

  return RL * (VCC - vout) / vout;
}

float MQ2::toPPM(float ratio, float a, float b) {
  if (isnan(ratio) || isinf(ratio) || ratio <= 0.0f)
    return 0.0f;
  return a * powf(ratio, b);
}
