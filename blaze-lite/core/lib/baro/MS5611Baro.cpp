/**
 * @file MS5611Baro.cpp
 * @brief Implementation of the MS5611Baro wrapper class
 */

#include "MS5611Baro.h"

MS5611Baro::MS5611Baro(uint8_t CS) : cs_pin(CS), baro(CS), _initialized(false) {
}

bool MS5611Baro::init() {
  if (baro.begin()) {
    _initialized = true;

    // Reset the sensor
    baro.reset();

    return true;
  }
  _initialized = false;
  return false;
}

bool MS5611Baro::isReady() const {
  return _initialized;
}

int MS5611Baro::read() {
  if (!_initialized) return -1;
  return baro.read();
}

float MS5611Baro::getPressure() {
  if (!_initialized) return 0.0f;
  return baro.getPressure();
}

float MS5611Baro::getTemperature() {
  if (!_initialized) return 0.0f;
  return baro.getTemperature();
}

uint32_t MS5611Baro::getDeviceID() {
  if (!_initialized) return 0;
  return baro.getDeviceID();
}

float MS5611Baro::getAltitude() {
  if (!_initialized) return 0.0f;
  return baro.getAltitude();
}
