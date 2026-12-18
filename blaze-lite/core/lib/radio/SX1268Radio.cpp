#include <Arduino.h>
#include "SX1268Radio.h"
#include <SPI.h>

volatile bool SX1268Radio::packet_received = false;

/**
 * DIO1 interrupt: fires on RX done (and TX done during send()).
 * Only sets a flag - all SPI traffic happens in the main loop, so the radio
 * never touches the shared SPI bus from an ISR (SD card, flash, baro are on it too).
 */
void SX1268Radio::onDio1() {
  packet_received = true;
}

SX1268Radio::SX1268Radio(uint8_t CS, uint8_t DIO1, uint8_t RST, uint8_t BUSY,
                         uint32_t TXEN, uint32_t RXEN, SPIClass& spi)
    : module(CS, DIO1, RST, BUSY, spi), radio(&module), txen_pin(TXEN), rxen_pin(RXEN) {
  max_message_length = RADIOLIB_SX126X_MAX_PACKET_LENGTH;
  call_sign = "";
}

/**
 * For long range transmission, a call sign is required.
 */
void SX1268Radio::setCallSign(String sign) {
  call_sign = sign;
}

bool SX1268Radio::init(float freq) {
  return init(freq, LoRaConfig());
}

/**
 * Initializes radio. Handles reset, TCXO, RF switch, frequency, modem and power config,
 * then leaves the radio in continuous receive.
 */
bool SX1268Radio::init(float freq, const LoRaConfig& config) {
  // E22-400M22S is rated for 410-493 MHz, even though SX1268 goes to 810 MHz.
  if (freq < 410.0f || freq > 493.0f) {
    Serial.println("Radio frequency outside E22-400M22S range (410-493 MHz)!");
    return false;
  }

  // TXEN/RXEN are toggled automatically by RadioLib on every mode change.
  radio.setRfSwitchPins(rxen_pin, txen_pin);

  // begin() resets the chip via NRST, configures TCXO on DIO3, runs calibration
  // (including image calibration for freq) and sets the modem parameters.
  int16_t state = radio.begin(freq,
                              config.bandwidthKHz,
                              config.spreadingFactor,
                              config.codingRate,
                              config.syncWord,
                              MAX_CHIP_TX_POWER_DBM,
                              config.preambleLength,
                              TCXO_VOLTAGE);

  if (state != RADIOLIB_ERR_NONE) {
    Serial.print("Failed to init radio! RadioLib error ");
    Serial.println(state);

    return false;
  }

  // begin() leaves this at 60 mA, too low for 22 dBm. setOutputPower() preserves it.
  state = radio.setCurrentLimit(TX_CURRENT_LIMIT_MA);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.print("Failed to set radio current limit! RadioLib error ");
    Serial.println(state);

    return false;
  }

  radio.setPacketReceivedAction(onDio1);

  return startReceive();
}

/**
 * Sets SX1268 chip output power in dBm (-9 .. MAX_CHIP_TX_POWER_DBM).
 * Higher values are clamped to the maximum.
 */
bool SX1268Radio::setTxPower(int8_t chipPowerDbm) {
  if (chipPowerDbm > MAX_CHIP_TX_POWER_DBM) {
    chipPowerDbm = MAX_CHIP_TX_POWER_DBM;
  }

  return radio.setOutputPower(chipPowerDbm) == RADIOLIB_ERR_NONE;
}

/**
 * Send a packet and wait for radio to send. Returns to receive afterwards.
 * Warning: This fuction will discard any packet that has not been read, so always call recv() before
 * sending a new packet.
 */
bool SX1268Radio::send(const uint8_t* buf, uint8_t len, bool send_call_sign) {
  int16_t state;

  if (!call_sign.equals("") && send_call_sign) {
    size_t total = len + call_sign.length();
    if (total > max_message_length) {
      return false;
    }

    uint8_t tempBuf[total];
    memcpy(tempBuf, call_sign.c_str(), call_sign.length());
    memcpy(tempBuf + call_sign.length(), buf, len);
    state = radio.transmit(tempBuf, total);
  } else {
    state = radio.transmit(buf, len);
  }

  // TX-done also raises DIO1 and our ISR; it is not a received packet.
  packet_received = false;
  startReceive();

  return state == RADIOLIB_ERR_NONE;
}

/**
 * Wait for message to be received.
 */
size_t SX1268Radio::recv(uint8_t* buf, uint8_t len, uint32_t timeoutMs) {
  uint32_t t0 = millis();
  while ((millis() - t0) < timeoutMs) {
    if (available()) {
      size_t received = recv(buf, len);
      if (received > 0) {
        return received;
      }
    }
  }
  return 0;
}

/**
 * Check for received packets. Returns 0 if nothing was received or the CRC failed.
 */
size_t SX1268Radio::recv(uint8_t* buf, uint8_t len) {
  // len == 0 would make readData() copy the whole packet into buf.
  if (!packet_received || len == 0) {
    return 0;
  }
  packet_received = false;

  size_t packetLen = radio.getPacketLength();
  int16_t state = radio.readData(buf, len);

  // Continuous RX keeps the radio listening after readData(); no restart needed.
  if (state != RADIOLIB_ERR_NONE) {
    return 0;
  }

  return packetLen < len ? packetLen : len;
}


// Checks if a message has been received.
bool SX1268Radio::available() {
  return packet_received;
}

/// RSSI (dBm)of the last received packet.
float SX1268Radio::lastRssi() {
  return radio.getRSSI();
}

// SNR (dB) of the last received packet.
float SX1268Radio::lastSnr() {
  return radio.getSNR();
}

/// Start continuous receive mode. Returns true if successful.
bool SX1268Radio::startReceive() {
  int16_t state = radio.startReceive();

  if (state != RADIOLIB_ERR_NONE) {
    Serial.print("Failed to start receive! RadioLib error ");
    Serial.println(state);

    return false;
  }

  return true;
}
