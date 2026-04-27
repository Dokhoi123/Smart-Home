/**
 * @file RFID.h
 * @brief C++ Class for MFRC522 (RC522) RFID Reader
 * 
 * Simplified driver to read MIFARE card UIDs via SPI.
 */

#ifndef RFID_H
#define RFID_H

#include <stdint.h>
#include <string>
#include "driver/spi_master.h"
#include "driver/gpio.h"

class RFID {
public:
    /**
     * @param ssPin  Slave Select (CS) pin
     * @param rstPin Reset pin
     * @param mosiPin MOSI pin for SPI bus (default 23)
     * @param misoPin MISO pin for SPI bus (default 19)
     * @param sclkPin SCLK pin for SPI bus (default 18)
     */
    RFID(uint8_t ssPin, uint8_t rstPin, uint8_t mosiPin = 23, uint8_t misoPin = 19, uint8_t sclkPin = 18);

    /**
     * @brief Initialize SPI and MFRC522.
     * @return true if initialization and testAlive succeed.
     */
    bool begin();
    
    /**
     * @brief Check if the RC522 chip is responding and alive via SPI.
     * @return true if the firmware version is recognized.
     */
    bool testAlive();

    /**
     * @brief Check if a new card is in the reading range.
     * @return true if a card is detected.
     */
    bool isNewCardPresent();

    /**
     * @brief Read the UID of the detected card.
     * @param uidBuffer Buffer to store the UID (at least 10 bytes recommended).
     * @param bufferSize Size of the buffer.
     * @return Number of bytes read (usually 4 or 7), or 0 if failed.
     */
    uint8_t readUID(uint8_t* uidBuffer, uint8_t bufferSize);

    /**
     * @brief Convert UID bytes to a hex string for logging.
     * @param uid UID buffer.
     * @param size Size of UID.
     * @return String representation (e.g. "DE AD BE EF").
     */
    static std::string uidToString(const uint8_t* uid, uint8_t size);

    uint8_t _ssPin;
    uint8_t _rstPin;
    uint8_t _mosiPin;
    uint8_t _misoPin;
    uint8_t _sclkPin;
    spi_device_handle_t _spi;

    /* MFRC522 Registers */
    enum Register {
        CommandReg    = 0x01 << 1,
        ComIrqReg     = 0x04 << 1,
        ErrorReg      = 0x06 << 1,
        FIFODataReg   = 0x09 << 1,
        FIFOLevelReg  = 0x0A << 1,
        ControlReg    = 0x0C << 1,
        BitFramingReg = 0x0D << 1,
        ModeReg       = 0x11 << 1,
        TxControlReg  = 0x14 << 1,
        TxASKReg      = 0x15 << 1,
        TModeReg      = 0x2A << 1,
        TPrescalerReg = 0x2B << 1,
        TReloadRegH   = 0x2C << 1,
        TReloadRegL   = 0x2D << 1,
        VersionReg    = 0x37 << 1,
    };

    /* Commands */
    enum Command {
        PCD_IDLE       = 0x00,
        PCD_TRANSCIEVE = 0x0C,
        PCD_RESET      = 0x0F,
    };

    void writeReg(uint8_t reg, uint8_t val);
    uint8_t readReg(uint8_t reg);
    void setBitMask(uint8_t reg, uint8_t mask);
    void clearBitMask(uint8_t reg, uint8_t mask);
    
    // Internal card communication
    uint8_t communicateWithCard(uint8_t command, uint8_t* sendData, uint8_t sendLen, uint8_t* backData, uint16_t* backLen);
};

#endif
