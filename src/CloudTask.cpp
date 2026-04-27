/**
 * @file CloudTask.cpp
 * @brief Task đẩy SensorData lên Firebase + 1 Master stream lắng nghe toàn bộ
 * thay đổi
 *
 * THAY ĐỔI:
 *  - SSE parser viết lại theo kiểu split-by-"\n\n": đơn giản, khó sai.
 *  - Thêm log đầy đủ ở mỗi event để debug đường đi /controls, /users, /password
 *  - handlePasswordsChange: nhận cả Number lẫn String (HTML đang lưu Number)
 *  - Push delta cho sensor (1s min, 4s heartbeat)
 */

#include "CloudTask.h"
#include "FlashStorage.h"
#include "SensorData.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_wifi.h" // Thêm thư viện WiFi để chỉnh Power Save
#include <cmath>
#include <string>

static const char *TAG = "CLOUD_TASK";

CloudTask::CloudTask(const char *firebaseUrl, QueueHandle_t sensorQueue,
                     gpio_num_t lightPin, gpio_num_t fanPin, WiFiManager &wifi,
                     FlashStorage &storage, AlarmTask &alarmTask)
    : _cloud(firebaseUrl), _sensorQueue(sensorQueue), _lightPin(lightPin),
      _fanPin(fanPin), _wifi(wifi), _storage(storage), _alarmTask(alarmTask),
      _firebaseUrl(firebaseUrl) {}

void CloudTask::start() {
  // Upload sang Core 1, ưu tiên thấp
  xTaskCreatePinnedToCore(taskFunc, "FB_Upload", 8192, this, 2, NULL, 1);
  // Stream sang Core 0 (cùng WiFi), ưu tiên rất cao (10) để phản hồi tức thì
  xTaskCreatePinnedToCore(streamMasterTaskFunc, "FB_Stream", 8192, this, 10,
                          NULL, 0);
}

/* ============================================================
 *                      UPLOAD TASK
 * ============================================================ */
void CloudTask::taskFunc(void *p) { static_cast<CloudTask *>(p)->run(); }

void CloudTask::run() {
  ESP_LOGD(TAG, "Upload task started. Đang chờ WiFi...");

  // Chờ WiFi kết nối xong
  _wifi.waitConnected(portMAX_DELAY);

  // TẮT Power Save để giảm độ trễ (Latency) - Cách 1
  esp_wifi_set_ps(WIFI_PS_NONE);
  ESP_LOGW(TAG, "WiFi Power Save DISABLED. Chế độ phản hồi tức thì!");

  SensorData data;

  static float lastTemp = -999, lastHum = -999;
  static bool lastGas = false;
  static uint32_t lastPushTime = 0;

  for (;;) {
    if (xQueueReceive(_sensorQueue, &data, portMAX_DELAY) == pdTRUE) {
      uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
      bool forcePush =
          (lastPushTime == 0 || (now - lastPushTime > 30000)); // Heartbeat 30s

      if (data.type == SENSOR_DHT11) {
        float dT = fabsf(data.dht11.temperature - lastTemp);
        float dH = fabsf(data.dht11.humidity - lastHum);

        if (dT >= 0.5f || dH >= 2.0f || forcePush) {
          ESP_LOGI(TAG, "Push DHT11 -> T:%.1f H:%.1f (Delta or Heartbeat)",
                   data.dht11.temperature, data.dht11.humidity);

          cJSON *root = cJSON_CreateObject();
          cJSON_AddNumberToObject(root, "temperature", data.dht11.temperature);
          cJSON_AddNumberToObject(root, "humidity", data.dht11.humidity);
          if (_cloud.patchJSON("/sensor.json", root)) {
            lastTemp = data.dht11.temperature;
            lastHum = data.dht11.humidity;
            lastPushTime = now;
          }
          cJSON_Delete(root);
        }
      } else if (data.type == SENSOR_MQ2) {
        bool isGasAlert =
            (data.mq2.lpg > GAS_THRESHOLD || data.mq2.co > GAS_THRESHOLD ||
             data.mq2.smoke > GAS_THRESHOLD);

        if (isGasAlert != lastGas || forcePush) {
          if (_cloud.patchBool("/sensor.json", "gas", isGasAlert)) {
            ESP_LOGI(TAG, "Push MQ2 -> Gas:%d (Delta or Heartbeat)",
                     isGasAlert);
            lastGas = isGasAlert;
            lastPushTime = now;
          }
        }
      }
    }
  }
}

/* ============================================================
 *           MASTER STREAM TASK
 * ============================================================ */
void CloudTask::streamMasterTaskFunc(void *p) {
  static_cast<CloudTask *>(p)->streamMasterRun();
}

void CloudTask::streamMasterRun() {
  ESP_LOGI(TAG, "Master Stream task started. Đang chờ WiFi...");
  if (!_wifi.waitConnected(0)) {
    ESP_LOGE(TAG, "WiFi failed. Stream task stopping.");
    vTaskDelete(NULL);
    return;
  }

  std::string streamUrl = _firebaseUrl + "/app_data.json";

  esp_http_client_config_t config = {};
  config.url = streamUrl.c_str();
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.timeout_ms = 15000; // Giảm xuống 15s để phát hiện mất kết nối nhanh hơn
  config.keep_alive_enable = true;
  config.buffer_size = 10240; // Tăng buffer lên 10KB cho các bản dump dữ liệu lớn

  while (1) {
    esp_http_client_handle_t client = esp_http_client_init(&config);
    esp_http_client_set_header(client, "Accept", "text/event-stream");

    esp_err_t err = esp_http_client_open(client, 0);
    if (err == ESP_OK) {
      esp_http_client_fetch_headers(client);
      ESP_LOGI(TAG, "Connected to Master Stream: %s", streamUrl.c_str());

      char buffer[2048]; // Tăng buffer đọc cục bộ
      int read_len;
      std::string payload;
      payload.reserve(4096); // Dự phòng bộ nhớ lớn hơn tránh realloc

      while ((read_len = esp_http_client_read(client, buffer,
                                              sizeof(buffer) - 1)) > 0) {
        payload.append(buffer, read_len);

        size_t end_pos;
        while ((end_pos = payload.find("\n\n")) != std::string::npos) {
          std::string block = payload.substr(0, end_pos);
          payload.erase(0, end_pos + 2);

          if (block.find("keep-alive") != std::string::npos)
            continue;

          size_t data_pos = block.find("data: ");
          if (data_pos == std::string::npos)
            continue;

          std::string json_str = block.substr(data_pos + 6);
          // Trim whitespace/newlines
          size_t first = json_str.find_first_not_of(" \n\r\t");
          size_t last = json_str.find_last_not_of(" \n\r\t");
          if (first == std::string::npos)
            continue;
          json_str = json_str.substr(first, (last - first + 1));

          cJSON *root = cJSON_Parse(json_str.c_str());
          if (!root)
            continue;

          cJSON *path_obj = cJSON_GetObjectItem(root, "path");
          cJSON *data_obj = cJSON_GetObjectItem(root, "data");

          if (path_obj && path_obj->valuestring) {
            const char *pathStr = path_obj->valuestring;
            if (strcmp(pathStr, "/") == 0) {
              cJSON *users = cJSON_GetObjectItem(data_obj, "users");
              if (users)
                handleUsersChange("/", users);

              cJSON *pass = cJSON_GetObjectItem(data_obj, "password");
              if (pass)
                handlePasswordsChange("/", pass);

              cJSON *ctrls = cJSON_GetObjectItem(data_obj, "controls");
              if (ctrls)
                handleControlsChange("/", ctrls);
            } else if (strncmp(pathStr, "/users", 6) == 0) {
              handleUsersChange(pathStr + 6, data_obj);
            } else if (strncmp(pathStr, "/password", 9) == 0) {
              handlePasswordsChange(pathStr + 9, data_obj);
            } else if (strncmp(pathStr, "/controls", 9) == 0) {
              handleControlsChange(pathStr + 9, data_obj);
            }
          }
          cJSON_Delete(root);
        }

        if (payload.length() > 16384)
          payload.clear(); // Safety: tránh tràn bộ nhớ nếu stream bị rác
      }
      ESP_LOGW(TAG, "Stream đóng. Reconnect...");
      esp_http_client_close(client);
    } else {
      ESP_LOGE(TAG, "Open fail: %s", esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);
    vTaskDelay(pdMS_TO_TICKS(1500));
  }
}

/* ============================================================
 *                  HANDLERS & HELPERS
 * ============================================================ */
static bool getBoolValue(cJSON *node) {
  if (!node)
    return false;
  if (cJSON_IsBool(node))
    return cJSON_IsTrue(node);
  if (cJSON_IsNumber(node))
    return node->valuedouble > 0;
  if (cJSON_IsString(node)) {
    return (strcmp(node->valuestring, "1") == 0 ||
            strcasecmp(node->valuestring, "true") == 0);
  }
  return false;
}

void CloudTask::handleUsersChange(const std::string &path, cJSON *data) {
  auto saveUIDToNVS = [&](const std::string &uid) {
    for (int i = 1; i <= 10; i++) {
      char key[12];
      snprintf(key, sizeof(key), "uid_%03d", i);
      if (_storage.getString(key, "") == uid)
        return;
    }
    for (int i = 1; i <= 10; i++) {
      char key[12];
      snprintf(key, sizeof(key), "uid_%03d", i);
      if (_storage.getString(key, "").empty()) {
        _storage.putString(key, uid);
        ESP_LOGI(TAG, "Lưu UID [%s] -> %s", uid.c_str(), key);
        return;
      }
    }
    ESP_LOGW(TAG, "NVS đầy 10 slot UID!");
  };

  auto deleteUIDFromNVS = [&](const std::string &uid) {
    for (int i = 1; i <= 10; i++) {
      char key[12];
      snprintf(key, sizeof(key), "uid_%03d", i);
      if (_storage.getString(key, "") == uid) {
        _storage.removeKey(key);
        ESP_LOGI(TAG, "Xóa UID [%s] khỏi %s", uid.c_str(), key);
        return;
      }
    }
  };

  auto printNVSUsers = [&]() {
    ESP_LOGI(TAG, "==== UID đang lưu trong NVS ====");
    int cnt = 0;
    for (int i = 1; i <= 10; i++) {
      char key[12];
      snprintf(key, sizeof(key), "uid_%03d", i);
      std::string s = _storage.getString(key, "");
      if (!s.empty()) {
        ESP_LOGI(TAG, "  %s -> %s", key, s.c_str());
        cnt++;
      }
    }
    if (cnt == 0)
      ESP_LOGI(TAG, "  (trống)");
  };

  if (path == "/") {
    if (cJSON_IsObject(data)) {
      for (int i = 1; i <= 10; i++) {
        char key[12];
        snprintf(key, sizeof(key), "uid_%03d", i);
        _storage.removeKey(key);
      }
      cJSON *child = data->child;
      while (child) {
        std::string uuid = child->string;
        cJSON *name_obj = cJSON_GetObjectItem(child, "name");
        std::string nameStr = (name_obj && name_obj->valuestring)
                                  ? name_obj->valuestring
                                  : "Unknown";
        ESP_LOGI(TAG, "  -> UID: %-10s | Tên: %s", uuid.c_str(),
                 nameStr.c_str());
        saveUIDToNVS(uuid);
        child = child->next;
      }
      printNVSUsers();
    }
    return;
  }

  size_t first_slash = path.find('/', 0);
  size_t second_slash = path.find('/', 1);
  std::string uuid;
  if (first_slash != std::string::npos) {
    uuid = (second_slash != std::string::npos)
               ? path.substr(first_slash + 1, second_slash - first_slash - 1)
               : path.substr(first_slash + 1);
  }
  if (uuid.empty())
    return;

  if (cJSON_IsNull(data) && second_slash == std::string::npos) {
    ESP_LOGW(TAG, "[Users] XÓA UID: %s", uuid.c_str());
    deleteUIDFromNVS(uuid);
    printNVSUsers();
  } else {
    if (cJSON_IsObject(data) && second_slash == std::string::npos) {
      cJSON *name_obj = cJSON_GetObjectItem(data, "name");
      std::string nameStr = (name_obj && name_obj->valuestring)
                                ? name_obj->valuestring
                                : "Unknown";
      ESP_LOGI(TAG, "[Users] THÊM: %s | %s", uuid.c_str(), nameStr.c_str());
    } else {
      ESP_LOGI(TAG, "[Users] UPDATE: %s", uuid.c_str());
    }
    saveUIDToNVS(uuid);
    if (second_slash == std::string::npos)
      printNVSUsers();
  }
}

void CloudTask::handlePasswordsChange(const std::string &path, cJSON *data) {
  // Helper: lấy chuỗi PIN từ cJSON, hỗ trợ cả String và Number
  auto extractPin = [](cJSON *node) -> std::string {
    if (!node)
      return "";
    if (cJSON_IsString(node) && node->valuestring) {
      return node->valuestring;
    }
    if (cJSON_IsNumber(node)) {
      char buf[32];
      snprintf(buf, sizeof(buf), "%.0f", node->valuedouble);
      return buf;
    }
    return "";
  };

  ESP_LOGI(TAG, "[Pass] handlePasswordsChange path='%s'", path.c_str());

  if (path == "/") {
    // Có 2 khả năng:
    //   (a) HTML: app_data/password = <Number>  (single global password)
    //   (b) Per-UID:  app_data/password = { uid1: "1234", uid2: "5678" }
    if (cJSON_IsObject(data)) {
      ESP_LOGI(TAG, "==== INITIAL LOAD PASSWORDS (per-UID) ====");
      cJSON *child = data->child;
      while (child) {
        std::string uid = child->string ? child->string : "";
        std::string pin = extractPin(child);
        if (!uid.empty() && !pin.empty()) {
          std::string key = "p_" + uid;
          if (key.length() <= 15) {
            _storage.putString(key.c_str(), pin);
            ESP_LOGI(TAG, "  PIN[%s] = %s", uid.c_str(), pin.c_str());
          }
        }
        child = child->next;
      }
    } else {
      // Single global password (đúng với cấu trúc HTML đang dùng)
      std::string pin = extractPin(data);
      if (!pin.empty()) {
        _storage.putString("global_pwd", pin);
        ESP_LOGI(TAG, "[Pass] Global password = %s", pin.c_str());
      } else {
        ESP_LOGW(TAG, "[Pass] data không phải Object/String/Number");
      }
    }
    return;
  }

  // path != "/" => /<uid>  (per-UID branch)
  std::string uid = path.substr(1);
  if (uid.empty())
    return;

  std::string key = "p_" + uid;
  if (key.length() > 15) {
    ESP_LOGW(TAG, "[Pass] UID quá dài: %s", uid.c_str());
    return;
  }

  if (cJSON_IsNull(data)) {
    _storage.removeKey(key.c_str());
    ESP_LOGW(TAG, "Xóa PIN của UID: %s", uid.c_str());
  } else {
    std::string pin = extractPin(data);
    if (!pin.empty()) {
      _storage.putString(key.c_str(), pin);
      ESP_LOGI(TAG, "Lưu PIN[%s] = %s", uid.c_str(), pin.c_str());
    }
  }
}

void CloudTask::handleControlsChange(const std::string &path, cJSON *data) {
  ESP_LOGI(TAG, "[Ctrl] handleControlsChange path='%s' dataType=%d",
           path.c_str(), data ? data->type : -1);

  if (path == "/") {
    if (cJSON_IsObject(data)) {
      cJSON *light = cJSON_GetObjectItem(data, "light");
      cJSON *fan = cJSON_GetObjectItem(data, "fan");
      if (light) {
        bool v = getBoolValue(light);
        ESP_LOGI(TAG, "[Ctrl] Init light=%d -> GPIO%d", v, _lightPin);
        gpio_set_level(_lightPin, v);
      }
      if (fan) {
        bool v = getBoolValue(fan);
        if (v == false && _alarmTask.isAlarming()) {
          ESP_LOGW(TAG, "[Ctrl] Alarm active, ignore manual fan off");
        } else {
          ESP_LOGI(TAG, "[Ctrl] Init fan=%d -> GPIO%d", v, _fanPin);
          gpio_set_level(_fanPin, v);
        }
      }
    }
    return;
  }

  if (path == "/light") {
    bool v = getBoolValue(data);
    ESP_LOGI(TAG, "[Ctrl] light=%d -> GPIO%d", v, _lightPin);
    gpio_set_level(_lightPin, v);
  } else if (path == "/fan") {
    bool v = getBoolValue(data);
    if (v == false && _alarmTask.isAlarming()) {
      ESP_LOGW(TAG, "[Ctrl] Alarm active, ignore manual fan off");
    } else {
      ESP_LOGI(TAG, "[Ctrl] fan=%d -> GPIO%d", v, _fanPin);
      gpio_set_level(_fanPin, v);
    }
  } else {
    ESP_LOGW(TAG, "[Ctrl] path không khớp /light hoặc /fan: '%s'",
             path.c_str());
  }
}