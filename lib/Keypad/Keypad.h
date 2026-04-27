/**
 * @file Keypad.h
 * @brief C++ Class for Matrix Keypad scanning.
 */

#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>
#include "driver/gpio.h"

class Keypad {
public:
    /**
     * @param rowPins Array of 4 ROW GPIO pins.
     * @param colPins Array of 4 COLUMN GPIO pins.
     */
    Keypad(const uint8_t* rowPins, const uint8_t* colPins);

    /**
     * @brief Initialize GPIOs.
     */
    void begin();

    /**
     * @brief Scan the matrix and return the pressed key.
     * @return The character of the pressed key, or '\0' if none.
     */
    char getKey();

private:
    uint8_t _rowPins[4];
    uint8_t _colPins[4];
    
    static const char _keys[4][4];
    uint32_t _lastScanTime;
    char _lastKey;
};

#endif
