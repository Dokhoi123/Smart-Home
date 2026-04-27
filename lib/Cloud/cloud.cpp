#include "cloud.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include <cstring>

static const char *TAG = "CLOUD";

Cloud::Cloud(const std::string &dbUrl) : _dbUrl(dbUrl) {
  // Khởi tạo client 1 lần duy nhất khi object Cloud được tạo
  esp_http_client_config_t config = {};
  config.url = _dbUrl.c_str();
  config.timeout_ms = 5000; // Thời gian chờ cho mỗi request
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.keep_alive_enable = true; // BẬT tính năng giữ kết nối bền bỉ[cite: 3]
  config.buffer_size = 1024;       // Giảm buffer nếu chỉ gửi sensor data nhỏ

  _client = esp_http_client_init(&config);
  if (!_client) {
    ESP_LOGE(TAG, "Khởi tạo HTTP Client thất bại!");
  }
}

Cloud::~Cloud() {
  // Giải phóng bộ nhớ khi object bị xóa[cite: 3]
  if (_client) {
    esp_http_client_cleanup(_client);
  }
}

bool Cloud::performPatch(const std::string &endpoint, const char *post_data) {
  if (!_client)
    return false;

  std::string full_url = _dbUrl + endpoint;

  // Cập nhật cấu hình cho handle có sẵn thay vì tạo mới[cite: 3]
  esp_http_client_set_url(_client, full_url.c_str());
  esp_http_client_set_method(_client, HTTP_METHOD_PATCH);
  esp_http_client_set_header(_client, "Content-Type", "application/json");
  esp_http_client_set_post_field(_client, post_data, strlen(post_data));

  // Thực hiện gọi API (Sẽ nhanh hơn rất nhiều vì không phải handshake
  // lại)[cite: 3]
  esp_err_t err = esp_http_client_perform(_client);
  bool success = false;

  if (err == ESP_OK) {
    int status_code = esp_http_client_get_status_code(_client);
    success = (status_code == 200 || status_code == 204);
    ESP_LOGD(TAG, "PATCH %s - Status: %d", endpoint.c_str(), status_code);
  } else {
    ESP_LOGE(TAG, "PATCH request failed: %s", esp_err_to_name(err));
    // Nếu lỗi do mất kết nối, esp_http_client_perform sẽ tự động reconnect ở
    // lần gọi sau
  }

  // TUYỆT ĐỐI KHÔNG gọi esp_http_client_cleanup ở đây để giữ kết nối sống[cite:
  // 3]
  return success;
}

// Các hàm patchBool, patchFloat... bên dưới giữ nguyên logic gọi
// performPatch[cite: 3]
bool Cloud::patchJSON(const std::string &path, cJSON *root) {
  if (!root)
    return false;
  char *post_data = cJSON_PrintUnformatted(root);
  bool res = performPatch(path, post_data);
  free(post_data);
  return res;
}

// Tối ưu hàm patchBool có sẵn: Không dùng cJSON
bool Cloud::patchBool(const std::string &path, const std::string &key,
                      bool value) {
  char buf[64];
  // Tự tạo chuỗi JSON thô: {"key":true}
  snprintf(buf, sizeof(buf), "{\"%s\":%s}", key.c_str(),
           value ? "true" : "false");
  return performPatch(path, buf);
}

// Tối ưu hàm patchFloat có sẵn: Không dùng cJSON
bool Cloud::patchFloat(const std::string &path, const std::string &key,
                       float value) {
  char buf[64];
  // Tự tạo chuỗi JSON thô: {"key":25.5}[cite: 3]
  snprintf(buf, sizeof(buf), "{\"%s\":%.1f}", key.c_str(), value);
  return performPatch(path, buf);
}

// Tối ưu hàm patchString có sẵn: Không dùng cJSON[cite: 3]
bool Cloud::patchString(const std::string &path, const std::string &key,
                        const std::string &value) {
  char buf[128];
  // Tự tạo chuỗi JSON thô: {"key":"value"}[cite: 3]
  snprintf(buf, sizeof(buf), "{\"%s\":\"%s\"}", key.c_str(), value.c_str());
  return performPatch(path, buf);
}