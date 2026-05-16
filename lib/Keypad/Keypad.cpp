/**
 * @file Keypad.cpp
 * @brief Matrix Keypad scanning implementation.
 */

#include "Keypad.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "rom/ets_sys.h"

const char Keypad::_keys[4][4] = {{'1', '2', '3', 'A'},
                                  {'4', '5', '6', 'B'},
                                  {'7', '8', '9', 'C'},
                                  {'*', '0', '#', 'D'}};

Keypad::Keypad(const uint8_t *rowPins, const uint8_t *colPins)
    : _lastScanTime(0), _lastKey('\0') {
  for (int i = 0; i < 4; i++) {
    _rowPins[i] = rowPins[i];
    _colPins[i] = colPins[i];
  }
}

void Keypad::begin() {
  for (int i = 0; i < 4; i++) {
    gpio_reset_pin((gpio_num_t)_rowPins[i]);
    gpio_set_direction((gpio_num_t)_rowPins[i], GPIO_MODE_OUTPUT);
    gpio_set_level((gpio_num_t)_rowPins[i], 1);

    gpio_reset_pin((gpio_num_t)_colPins[i]);
    gpio_set_direction((gpio_num_t)_colPins[i], GPIO_MODE_INPUT);
    gpio_set_pull_mode((gpio_num_t)_colPins[i], GPIO_PULLUP_ONLY);
  }
}

char Keypad::getKey() {
  // Simple software debounce/rate limit
  uint32_t now = esp_timer_get_time() / 1000;
  if (now - _lastScanTime < 20) {
    return '\0';
  }

  char currentKey = '\0';

  for (int r = 0; r < 4; r++) {
    // Pull one row LOW
    gpio_set_level((gpio_num_t)_rowPins[r], 0);

    // Thêm delay nhỏ (10us) để tín hiệu điện ổn định do điện dung ký sinh
    esp_rom_delay_us(10);

    for (int c = 0; c < 4; c++) {
      // Check if any column is pulled LOW
      if (gpio_get_level((gpio_num_t)_colPins[c]) == 0) {
        currentKey = _keys[r][c];
        break;
      }
    }

    // Restore row to HIGH
    gpio_set_level((gpio_num_t)_rowPins[r], 1);

    if (currentKey != '\0') {
      // Nếu tìm thấy phím thì thoát
      break;
    }
  }

  _lastScanTime = now;

  // Only return the key on state change (pressed) to avoid repeating
  if (currentKey != _lastKey) {
    if (currentKey != '\0') {
      ESP_LOGI("KEYPAD_HW", "Raw hardware key detected: %c", currentKey);
    }
    _lastKey = currentKey;
    return currentKey;
  }

  return '\0';
}
