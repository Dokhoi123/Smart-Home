#ifndef FLASH_STORAGE_H
#define FLASH_STORAGE_H

#include <stdint.h>
#include <string>
#include "esp_err.h"

class FlashStorage {
public:
    FlashStorage();
    ~FlashStorage();

    /**
     * @brief Initialize NVS flash and open a namespace
     * @param namespaceName The NVS namespace to open
     * @return true if successful, false otherwise
     */
    bool begin(const char* namespaceName = "storage");
    
    // Integer operations
    bool putInt(const char* key, int32_t value);
    int32_t getInt(const char* key, int32_t defaultValue = 0);
    
    // String operations
    bool putString(const char* key, const std::string& value);
    std::string getString(const char* key, const std::string& defaultValue = "");

    // Blob (binary data) operations
    bool putBlob(const char* key, const void* data, size_t length);
    bool getBlob(const char* key, void* data, size_t& length);

    // Key operations
    bool removeKey(const char* key);
    bool clear(); // Erase all keys in the current namespace

private:
    std::string _namespace;
};

#endif // FLASH_STORAGE_H
