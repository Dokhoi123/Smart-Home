/**
 * @file RFID.cpp
 * @brief Simplified RFID driver implementation for MFRC522.
 */

#include "RFID.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

RFID::RFID(uint8_t ssPin, uint8_t rstPin, uint8_t mosiPin, uint8_t misoPin, uint8_t sclkPin) 
    : _ssPin(ssPin), _rstPin(rstPin), _mosiPin(mosiPin), _misoPin(misoPin), _sclkPin(sclkPin), _spi(NULL) {}

bool RFID::testAlive() {
  uint8_t version = readReg(VersionReg);
  // Valid MFRC522 versions: 0x91 (v1.0), 0x92 (v2.0)
  // If it's 0x00, 0xFF, or 0x80, the communication usually failed.
  if (version == 0x00 || version == 0xFF) {
    ESP_LOGE("RFID", "Chip not responding! Version = 0x%02X", version);
    return false;
  }
  ESP_LOGD("RFID", "Found MFRC522 Version = 0x%02X", version);
  return true;
}

bool RFID::begin() {
  gpio_reset_pin((gpio_num_t)_ssPin);
  gpio_set_direction((gpio_num_t)_ssPin, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)_ssPin, 1);
  
  /* RST pin: bỏ qua nếu nối 3.3V trực tiếp (GPIO_NUM_NC = 0xFF) */
  if (_rstPin != 0xFF) {
    gpio_reset_pin((gpio_num_t)_rstPin);
    gpio_set_direction((gpio_num_t)_rstPin, GPIO_MODE_OUTPUT);
    gpio_set_level((gpio_num_t)_rstPin, 1);
  }

  spi_bus_config_t buscfg = {};
  buscfg.miso_io_num = _misoPin;
  buscfg.mosi_io_num = _mosiPin;
  buscfg.sclk_io_num = _sclkPin;
  buscfg.quadwp_io_num = -1;
  buscfg.quadhd_io_num = -1;
  buscfg.max_transfer_sz = 128;
  
  spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO);
  
  spi_device_interface_config_t devcfg = {};
  devcfg.clock_speed_hz = 1000000;
  devcfg.mode = 0;
  devcfg.spics_io_num = -1;
  devcfg.queue_size = 1;
  
  spi_bus_add_device(SPI3_HOST, &devcfg, &_spi);

  // Test if connection is valid before proceeding
  if (!testAlive()) {
    return false;
  }

  // Reset MFRC522
  writeReg(CommandReg, PCD_RESET);
  vTaskDelay(50 / portTICK_PERIOD_MS);

  // Initial configuration
  writeReg(
      TModeReg,
      0x8D); // TAuto=1; timer starts automatically at the end of transmission
  writeReg(TPrescalerReg, 0x3E); // TPreScaler = 0x03E + 0 = 62; f_timer = 13.56
                                 // MHz / (2*TPreScaler+1) = 106.25 kHz
  writeReg(TReloadRegH, 0);      // Reload value High
  writeReg(TReloadRegL, 30);     // Reload value Low (30 ticks)
  
  writeReg(TxASKReg, 0x40);      // 100% ASK modulation for MIFARE cards

  // Enable Antenna
  uint8_t txCtrl = readReg(TxControlReg);
  if ((txCtrl & 0x03) != 0x03) {
      writeReg(TxControlReg, txCtrl | 0x03); 
  }
  
  writeReg(ModeReg, 0x3D);       // CRC initial value 0x6363

  return true;
}

bool RFID::isNewCardPresent() {
  uint8_t buffer[2];
  uint16_t len = 0;
  uint8_t reqMode = 0x26; // REQA (Request all cards in IDLE state)

  writeReg(BitFramingReg, 0x07); // 7 bits transmission in the last byte
  uint8_t status =
      communicateWithCard(PCD_TRANSCIEVE, &reqMode, 1, buffer, &len);

  return (status == 0 && len == 16); // REQA response is 16 bits (ATQA)
}

uint8_t RFID::readUID(uint8_t *uidBuffer, uint8_t bufferSize) {
  uint8_t buffer[2];
  uint16_t len = 0;
  uint8_t cascade[2] = {
      0x93, 0x20}; // Anti-collision level 1 select code + NVB (bits to receive)

  writeReg(BitFramingReg, 0x00);
  uint8_t status =
      communicateWithCard(PCD_TRANSCIEVE, cascade, 2, uidBuffer, &len);

  if (status == 0 && len >= 32) {
    return len / 8; // Number of bytes (usually 4)
  }
  return 0;
}

std::string RFID::uidToString(const uint8_t *uid, uint8_t size) {
  std::string res = "";
  char buf[4];
  for (uint8_t i = 0; i < size; i++) {
    snprintf(buf, sizeof(buf), "%02X", uid[i]);
    res += buf;
  }
  return res;
}

/* ---- Private Helper Methods ---- */

void RFID::writeReg(uint8_t reg, uint8_t val) {
  gpio_set_level((gpio_num_t)_ssPin, 0);
  uint8_t tx_data[2] = { (uint8_t)(reg & 0x7E), val };
  spi_transaction_t t = {};
  t.length = 16;
  t.tx_buffer = tx_data;
  spi_device_polling_transmit(_spi, &t);
  gpio_set_level((gpio_num_t)_ssPin, 1);
}

uint8_t RFID::readReg(uint8_t reg) {
  gpio_set_level((gpio_num_t)_ssPin, 0);
  uint8_t tx_data[2] = { (uint8_t)(reg | 0x80), 0x00 };
  uint8_t rx_data[2] = { 0, 0 };
  spi_transaction_t t = {};
  t.length = 16;
  t.tx_buffer = tx_data;
  t.rx_buffer = rx_data;
  spi_device_polling_transmit(_spi, &t);
  gpio_set_level((gpio_num_t)_ssPin, 1);
  return rx_data[1];
}

void RFID::setBitMask(uint8_t reg, uint8_t mask) {
  uint8_t tmp = readReg(reg);
  writeReg(reg, tmp | mask);
}

void RFID::clearBitMask(uint8_t reg, uint8_t mask) {
  uint8_t tmp = readReg(reg);
  writeReg(reg, tmp & (~mask));
}

uint8_t RFID::communicateWithCard(uint8_t command, uint8_t *sendData,
                                  uint8_t sendLen, uint8_t *backData,
                                  uint16_t *backLen) {
  uint8_t waitIRq = (command == PCD_TRANSCIEVE) ? 0x30 : 0x00;

  writeReg(CommandReg, PCD_IDLE);
  writeReg(ComIrqReg, 0x7F);
  setBitMask(FIFOLevelReg, 0x80); // Flush FIFO

  for (uint8_t i = 0; i < sendLen; i++) {
    writeReg(FIFODataReg, sendData[i]);
  }

  writeReg(CommandReg, command);
  if (command == PCD_TRANSCIEVE) {
    setBitMask(BitFramingReg, 0x80); // StartSend=1
  }

  // Wait for completion or timeout
  uint16_t i = 2000;
  uint8_t n;
  do {
    n = readReg(ComIrqReg);
    i--;
  } while (i > 0 && !(n & 0x01) && !(n & waitIRq));

  clearBitMask(BitFramingReg, 0x80); // StartSend=0

  if (i != 0) {
    if (!(readReg(ErrorReg) & 0x1B)) { // No error reported
      uint8_t n_fifo = readReg(FIFOLevelReg);
      if (n_fifo > 0) {
        *backLen = n_fifo * 8;
        for (uint8_t j = 0; j < n_fifo; j++) {
          backData[j] = readReg(FIFODataReg);
        }
        return 0; // Success
      }
    }
  }
  return 1; // Error or Timeout
}
