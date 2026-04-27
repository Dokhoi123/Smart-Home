/**
 * @file SensorData.h
 * @brief Shared data types giữa SensorTask và CloudTask.
 */

#ifndef SENSOR_DATA_H
#define SENSOR_DATA_H

#include <stdint.h>

enum SensorType : uint8_t {
  SENSOR_DHT11,
  SENSOR_MQ2,
};

struct SensorData {
  SensorType type;
  union {
    struct {
      float temperature;
      float humidity;
    } dht11;
    struct {
      float lpg;
      float co;
      float smoke;
    } mq2;
  };
};

#endif // SENSOR_DATA_H
