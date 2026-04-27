/**
 * @file MQ2.h
 * @brief C++ Class driver for MQ2 Gas Sensor (LPG, Smoke, Hydrogen, CO)
 *
 * The MQ2 uses an analog output (ADC) representing gas concentration.
 * This driver handles calibration, voltage conversion, and Rs/Ro ratio
 * calculation to estimate gas concentrations in PPM.
 *
 * Usage:
 *   MQ2 mq2(34);              // GPIO34 (ADC pin, must be ADC1)
 *   mq2.begin();              // warm-up + auto-calibrate Ro
 *   float lpg   = mq2.readLPG();
 *   float co    = mq2.readCO();
 *   float smoke = mq2.readSmoke();
 *   bool  alarm = mq2.isGasDetected();
 *
 * Calibration:
 *   Run calibrate() in clean air for ~60s to get an accurate Ro baseline.
 *   The default Ro is 10.0f (kΩ), measured empirically from the datasheet.
 *
 * Wiring (Module):
 *   VCC  -> 5V (sensor needs 5V, but ESP32 ADC reads 3.3V max!)
 *   GND  -> GND
 *   AO   -> GPIO34 (Analog Out, use a voltage divider if VCC is 5V)
 *   DO   -> GPIO35 (Digital Out - optional threshold trigger)
 */

#ifndef MQ2_H
#define MQ2_H

#include <stdint.h>
#include "esp_adc/adc_oneshot.h"
#include "driver/gpio.h"

class MQ2 {
public:
  /**
   * @brief Construct an MQ2 instance.
   * @param analogChannel ADC1 channel for analog output.
   * @param digitalPin GPIO pin for digital threshold output (-1 to disable).
   */
  explicit MQ2(adc_channel_t analogChannel, int8_t digitalPin = -1);

  /**
   * @brief Initialize ADC and perform warm-up calibration.
   *
   * Reads the sensor multiple times in clean air to establish Ro baseline.
   * @param warmUpMs  Warm-up time in milliseconds (default: 3000ms for testing,
   *                  full spec requires 60s+ for accuracy).
   */
  void begin(uint32_t warmUpMs = 3000);

  /**
   * @brief Manually trigger Ro calibration in clean air.
   *
   * Call this after ensuring the sensor is in a clean environment.
   * The result is stored as the Ro reference resistance.
   *
   * @param samples Number of ADC samples to average (default: 50).
   */
  void calibrate(uint16_t samples = 50);

  /**
   * @brief Set Ro manually (in kΩ) if calibration is not possible.
   * @param ro Reference resistance in clean air (kΩ).
   */
  void setRo(float ro);

  /**
   * @brief Read LPG (Liquefied Petroleum Gas) concentration.
   * @return Concentration in PPM.
   */
  float readLPG();

  /**
   * @brief Read CO (Carbon Monoxide) concentration.
   * @return Concentration in PPM.
   */
  float readCO();

  /**
   * @brief Read Smoke concentration.
   * @return Concentration in PPM.
   */
  float readSmoke();

  /**
   * @brief Read Hydrogen (H2) concentration.
   * @return Concentration in PPM.
   */
  float readH2();

  /**
   * @brief Check if the digital threshold output is triggered.
   * @return true if gas detected above DO threshold, false otherwise.
   *         Always returns false if digitalPin is not configured.
   */
  bool isGasDetected() const;

  /**
   * @brief Get the raw ADC value.
   * @return Raw ADC reading.
   */
  int readRaw() const;

  /**
   * @brief Get the current Rs/Ro ratio.
   * @return Rs/Ro ratio used for PPM calculation.
   */
  float getRsRoRatio();

  /**
   * @brief Get the calibrated Ro value.
   * @return Ro in kΩ.
   */
  float getRo() const;

  adc_channel_t _adc_channel;
  adc_oneshot_unit_handle_t _adc_handle;
  int8_t   _digitalPin;
  float    _ro;
  bool     _isCalibrated;

  /* ADC configuration */
  static constexpr uint8_t  ADC_RESOLUTION  = 12;         /**< ESP32 ADC is 12-bit */
  static constexpr uint16_t ADC_MAX         = 4095;       /**< Max ADC reading      */
  static constexpr float    VCC             = 3.3f;       /**< Supply voltage (V)   */
  static constexpr float    RL              = 10.0f;      /**< Load resistance (kΩ) */
  static constexpr float    DEFAULT_RO      = 10.0f;      /**< Default Ro (kΩ)      */

  /*
   * Curve parameters for PPM calculation using log-log regression:
   *   PPM = A * (Rs/Ro) ^ B
   *
   * Derived from MQ2 datasheet sensitivity curves.
   *   [A, B] constants per gas type.
   */
  /* LPG    */ static constexpr float LPG_A   = 574.25f;  static constexpr float LPG_B   = -2.222f;
  /* CO     */ static constexpr float CO_A    = 36974.f;  static constexpr float CO_B    = -3.109f;
  /* Smoke  */ static constexpr float SMOKE_A = 3616.1f;  static constexpr float SMOKE_B = -2.675f;
  /* H2     */ static constexpr float H2_A    = 987.99f;  static constexpr float H2_B    = -2.162f;

  /**
   * @brief Read Rs (sensor resistance) based on current ADC value.
   * @return Rs in kΩ.
   */
  float readRs();

  /**
   * @brief Convert Rs/Ro ratio to PPM using log-log curve.
   * @param ratio  Rs/Ro ratio.
   * @param a      Curve constant A.
   * @param b      Curve exponent B.
   * @return Estimated gas concentration in PPM.
   */
  float toPPM(float ratio, float a, float b);
};

#endif /* MQ2_H */
