/**
 * @file AccessTask.h
 * @brief Task kiểm soát ra vào – quét RFID HOẶC nhập mật khẩu qua Keypad.
 *
 * Xác thực ĐỘC LẬP (chỉ cần 1 trong 2):
 *   - Quét thẻ RFID → UID đúng → mở cửa
 *   - Bấm '#' → nhập PIN → đúng → mở cửa
 *
 * Phần cứng được khởi tạo BÊN NGOÀI (trong app_main),
 * Task chỉ nhận reference tới các driver đã sẵn sàng.
 */

#ifndef ACCESS_TASK_H
#define ACCESS_TASK_H

#include "FlashStorage.h"
#include "Keypad.h"
#include "RFID.h"
#include "Servo.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"

/* ---- Trạng thái State Machine ---- */
enum AccessState : uint8_t {
  ACCESS_IDLE,      /* Chờ thẻ hoặc bấm '#' */
  ACCESS_ENTER_PIN, /* Đang nhập PIN */
  ACCESS_GRANTED,   /* Mở cửa */
  ACCESS_DENIED,    /* Từ chối */
};

class AccessTask {
public:
  /**
   * @brief Khởi tạo AccessTask với các driver đã được init sẵn.
   * @param rfid    Reference tới RFID driver (đã gọi begin())
   * @param keypad  Reference tới Keypad driver (đã gọi begin())
   * @param servo   Reference tới Servo driver (đã gọi begin())
   * @param storage Reference tới FlashStorage (đã gọi begin())
   */
  AccessTask(RFID &rfid, Keypad &keypad, Servo &servo, FlashStorage &storage);

  void start();

  AccessState getState() const { return _state; }

private:
  static void taskFunc(void *pvParameters);
  void run();

  /* State handlers */
  void handleIdle();
  void handleEnterPin();
  void handleGranted();
  void handleDenied();

  /* Helpers */
  bool isUIDRegistered(const std::string &uid);
  bool isPINValid(const std::string &pin);

  /* Hardware (references, không sở hữu) */
  RFID &_rfid;
  Keypad &_keypad;
  Servo &_servo;
  FlashStorage &_storage;

  /* State machine */
  AccessState _state;
  std::string _pinBuffer;
  TickType_t _pinEntryStart;

  /* Constants */
  static constexpr uint8_t DOOR_OPEN_ANGLE = 90;
  static constexpr uint8_t DOOR_CLOSE_ANGLE = 0;
  static constexpr uint32_t PIN_TIMEOUT_MS = 15000;
  static constexpr uint8_t MAX_PIN_LENGTH = 6;
  static constexpr uint32_t DOOR_OPEN_TIME_MS = 3000;
  static constexpr uint32_t TASK_STACK_SIZE = 4096;
  static constexpr UBaseType_t TASK_PRIORITY = 3;
};

#endif // ACCESS_TASK_H
