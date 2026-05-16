/**
 * @file AccessTask.cpp
 * @brief Task kiểm soát ra vào – UID hoặc PIN, chỉ cần đúng 1 cái.
 *
 * Luồng:
 *   IDLE:
 *     - Quét RFID → UID đúng → GRANTED (không cần PIN)
 *     - Quét RFID → UID lạ  → DENIED
 *     - Bấm '#'  → ENTER_PIN
 *
 *   ENTER_PIN:
 *     - Nhập số → '#' xác nhận → đúng PIN → GRANTED
 *                               → sai PIN → DENIED
 *     - Timeout 15s → DENIED
 *
 *   GRANTED: Mở cửa 3s → đóng → IDLE
 *   DENIED:  Chờ 2s → IDLE
 */

#include "AccessTask.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <cstring>

static const char *TAG = "ACCESS";

/* ---- Constructor ---- */

AccessTask::AccessTask(RFID &rfid, Keypad &keypad, Servo &servo,
                       FlashStorage &storage)
    : _rfid(rfid), _keypad(keypad), _servo(servo), _storage(storage),
      _state(ACCESS_IDLE), _pinEntryStart(0) {}

/* ---- Task Lifecycle ---- */

void AccessTask::start() {
  xTaskCreatePinnedToCore(taskFunc, "Access_Task", TASK_STACK_SIZE, this,
                          TASK_PRIORITY, NULL, 1);
}

void AccessTask::taskFunc(void *pvParameters) {
  static_cast<AccessTask *>(pvParameters)->run();
}

void AccessTask::run() {
  ESP_LOGD(TAG, "Task started (priority %d).", TASK_PRIORITY);

  for (;;) {
    switch (_state) {
    case ACCESS_IDLE:
      handleIdle();
      break;
    case ACCESS_ENTER_PIN:
      handleEnterPin();
      break;
    case ACCESS_GRANTED:
      handleGranted();
      break;
    case ACCESS_DENIED:
      handleDenied();
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

/* ======== State Handlers ======== */

void AccessTask::handleIdle() {
  /* --- Quét RFID: UID đúng → mở cửa luôn --- */
  if (_rfid.isNewCardPresent()) {
    uint8_t uid[10];
    uint8_t size = _rfid.readUID(uid, sizeof(uid));

    if (size > 0) {
      std::string uidStr = RFID::uidToString(uid, size);
      ESP_LOGI(TAG, "Card detected: %s", uidStr.c_str());

      if (isUIDRegistered(uidStr)) {
        ESP_LOGI(TAG, "UID [%s] VALID!", uidStr.c_str());
        _state = ACCESS_GRANTED;
      } else {
        ESP_LOGW(TAG, "UID [%s] UNKNOWN!", uidStr.c_str());
        _state = ACCESS_DENIED;
      }
      return;
    }
  }

  /* --- Keypad: Bấm số bất kỳ để bắt đầu nhập PIN --- */
  char key = _keypad.getKey();
  if (key != '\0') {
    if (key >= '0' && key <= '9') {
      ESP_LOGI(TAG, "PIN entry mode started.");
      _pinBuffer.clear();
      _pinBuffer += key;
      _pinEntryStart = xTaskGetTickCount();
      _state = ACCESS_ENTER_PIN;
    } else {
      ESP_LOGI(TAG,
               "Key '%c' ignored in IDLE state. Press a digit to enter PIN.",
               key);
    }
  }
}

void AccessTask::handleEnterPin() {
  /* Kiểm tra timeout */
  if ((xTaskGetTickCount() - _pinEntryStart) > pdMS_TO_TICKS(PIN_TIMEOUT_MS)) {
    ESP_LOGW(TAG, "PIN entry timeout!");
    _state = ACCESS_DENIED;
    return;
  }

  char key = _keypad.getKey();
  if (key == '\0')
    return;

  if (key == '*') {
    /* Xóa PIN và quay lại chờ */
    _pinBuffer.clear();
    ESP_LOGI(TAG, "PIN cleared. Returned to IDLE.");
    _state = ACCESS_IDLE;
  } else if (key >= '0' && key <= '9') {
    /* Nhập số */
    _pinBuffer += key;
    ESP_LOGD(TAG, "PIN: %s", _pinBuffer.c_str());

    /* Nếu đủ 4 số thì tự động kiểm tra ngay */
    if (_pinBuffer.length() == 4) {
      ESP_LOGI(TAG, "4 digits entered. Verifying PIN: %s", _pinBuffer.c_str());

      if (isPINValid(_pinBuffer)) {
        _state = ACCESS_GRANTED;
      } else {
        ESP_LOGW(TAG, "Wrong PIN!");
        _state = ACCESS_DENIED;
      }
    }
  }
}

void AccessTask::handleGranted() {
  ESP_LOGI(TAG, "✅ ACCESS GRANTED! Opening door...");

  _servo.write(DOOR_OPEN_ANGLE);
  vTaskDelay(pdMS_TO_TICKS(DOOR_OPEN_TIME_MS));
  _servo.write(DOOR_CLOSE_ANGLE);

  ESP_LOGI(TAG, "Door closed.");
  _pinBuffer.clear();
  _state = ACCESS_IDLE;
}

void AccessTask::handleDenied() {
  ESP_LOGW(TAG, "⛔ ACCESS DENIED!");
  vTaskDelay(pdMS_TO_TICKS(2000));

  _pinBuffer.clear();
  _state = ACCESS_IDLE;
}

/* ======== Helpers ======== */

bool AccessTask::isUIDRegistered(const std::string &uid) {
  /* Duyệt NVS: uid_001, uid_002, ... uid_010 */
  for (int i = 1; i <= 10; i++) {
    char key[12];
    snprintf(key, sizeof(key), "uid_%03d", i);

    std::string stored = _storage.getString(key, "");
    if (!stored.empty() && stored == uid) {
      ESP_LOGD(TAG, "UID matched at %s", key);
      return true;
    }
  }
  return false;
}

bool AccessTask::isPINValid(const std::string &pin) {
  /* Duyệt NVS: pin_001, pin_002, ... pin_010 */
  for (int i = 1; i <= 10; i++) {
    char key[12];
    snprintf(key, sizeof(key), "pin_%03d", i);

    std::string stored = _storage.getString(key, "");
    if (!stored.empty() && stored == pin) {
      ESP_LOGD(TAG, "PIN matched at %s", key);
      return true;
    }
  }
  return false;
}
