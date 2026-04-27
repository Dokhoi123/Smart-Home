#include "FlashStorage.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>

static const char *TAG = "FlashStorage";

FlashStorage::FlashStorage() : _namespace("storage") {}

FlashStorage::~FlashStorage() {}

bool FlashStorage::begin(const char *namespaceName) {
  if (namespaceName != nullptr) {
    _namespace = namespaceName;
  }

  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
      err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_LOGW(TAG, "NVS partition was truncated, erasing...");
    ESP_ERROR_CHECK(nvs_flash_erase());
    err = nvs_flash_init();
  }

  if (err == ESP_OK) {
    ESP_LOGD(TAG, "NVS Flash initialized successfully");
    return true;
  } else {
    ESP_LOGE(TAG, "Failed to initialize NVS Flash: %s", esp_err_to_name(err));
    return false;
  }
}

bool FlashStorage::putInt(const char *key, int32_t value) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READWRITE, &handle);
  if (err != ESP_OK)
    return false;

  err = nvs_set_i32(handle, key, value);
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }

  nvs_close(handle);
  return (err == ESP_OK);
}

int32_t FlashStorage::getInt(const char *key, int32_t defaultValue) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READONLY, &handle);
  if (err != ESP_OK)
    return defaultValue;

  int32_t value = 0;
  err = nvs_get_i32(handle, key, &value);

  nvs_close(handle);
  return (err == ESP_OK) ? value : defaultValue;
}

bool FlashStorage::putString(const char *key, const std::string &value) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READWRITE, &handle);
  if (err != ESP_OK)
    return false;

  err = nvs_set_str(handle, key, value.c_str());
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }

  nvs_close(handle);
  return (err == ESP_OK);
}

std::string FlashStorage::getString(const char *key,
                                    const std::string &defaultValue) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READONLY, &handle);
  if (err != ESP_OK)
    return defaultValue;

  size_t required_size = 0;
  err = nvs_get_str(handle, key, NULL, &required_size);
  if (err != ESP_OK || required_size == 0) {
    nvs_close(handle);
    return defaultValue;
  }

  char *buffer = new char[required_size];
  err = nvs_get_str(handle, key, buffer, &required_size);

  nvs_close(handle);

  if (err == ESP_OK) {
    std::string result(buffer);
    delete[] buffer;
    return result;
  } else {
    delete[] buffer;
    return defaultValue;
  }
}

bool FlashStorage::putBlob(const char *key, const void *data, size_t length) {
  if (data == nullptr || length == 0)
    return false;

  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READWRITE, &handle);
  if (err != ESP_OK)
    return false;

  err = nvs_set_blob(handle, key, data, length);
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }

  nvs_close(handle);
  return (err == ESP_OK);
}

bool FlashStorage::getBlob(const char *key, void *data, size_t &length) {
  if (data == nullptr)
    return false;

  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READONLY, &handle);
  if (err != ESP_OK)
    return false;

  size_t required_size = 0;
  err = nvs_get_blob(handle, key, NULL, &required_size);
  if (err == ESP_OK && required_size <= length) {
    err = nvs_get_blob(handle, key, data, &required_size);
    length = required_size;
  } else {
    err = ESP_FAIL; // size mismatch or not found
  }

  nvs_close(handle);
  return (err == ESP_OK);
}

bool FlashStorage::removeKey(const char *key) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READWRITE, &handle);
  if (err != ESP_OK)
    return false;

  err = nvs_erase_key(handle, key);
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }

  nvs_close(handle);
  return (err == ESP_OK);
}

bool FlashStorage::clear() {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(_namespace.c_str(), NVS_READWRITE, &handle);
  if (err != ESP_OK)
    return false;

  err = nvs_erase_all(handle);
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }

  nvs_close(handle);
  return (err == ESP_OK);
}
