#ifndef CLOUD_H
#define CLOUD_H

#include "cJSON.h"
#include "esp_http_client.h" // Thêm thư viện HTTP Client[cite: 4]
#include <stdint.h>
#include <string>

class Cloud {
public:
  Cloud(const std::string &dbUrl);
  ~Cloud();

  bool patchBool(const std::string &path, const std::string &key, bool value);
  bool patchFloat(const std::string &path, const std::string &key, float value);
  bool patchString(const std::string &path, const std::string &key,
                   const std::string &value);
  bool patchJSON(const std::string &path, cJSON *root);

private:
  std::string _dbUrl;
  esp_http_client_handle_t _client =
      nullptr; // Biến lưu trữ kết nối duy nhất[cite: 4]

  bool performPatch(const std::string &endpoint, const char *post_data);
};

#endif