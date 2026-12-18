#pragma once
#include <Arduino.h>
#include <RadioLib.h>

/**
 * Radio driver for the Ebyte E22-400M22S (Semtech SX1268, SPI, 22 dBm).
 *
 * Drop-in replacement for the RFM69HRadio class: same public API backed by RadioLib's SX1268 driver.
 * + some extra features
 */
class SX1268Radio {
public:
  // LoRa modem settings. Both ends of the link must use identical values.
  struct LoRaConfig {
    float    bandwidthKHz   = 500.0f;  ///< 7.8 .. 500 kHz
    uint8_t  spreadingFactor = 7;      ///< 5 .. 12
    uint8_t  codingRate      = 5;      ///< 5..8 => 4/5 .. 4/8
    uint8_t  syncWord        = RADIOLIB_SX126X_SYNC_WORD_PRIVATE;
    uint16_t preambleLength  = 8;
  };

  // SX1268 output power. The E22-400M22S has no external power amplifier, so this is also
  // roughly the antenna power (22 dBm = ~160 mW, the module's rated maximum).
  // WARNING: do NOT use 22 dBm with the E22-400M33S. Its external PA can be damaged by that
  // much input power; cap it at about 8 dBm there.
  static constexpr int8_t MAX_CHIP_TX_POWER_DBM = 22;

  // SX1268 over-current limit (mA). The module draws ~100 mA at 22 dBm, but RadioLib's begin()
  // sets 60 mA, which would limit the output power. 140 mA is the chip's maximum setting.
  static constexpr float TX_CURRENT_LIMIT_MA = 140.0f;

  // TCXO on the E22 is powered from SX1268 DIO3. The M22S manual confirms DIO3 but does not
  // state the voltage; 1.8 V is assumed.
  static constexpr float TCXO_VOLTAGE = 1.8f;

  explicit SX1268Radio(uint8_t CS, uint8_t DIO1, uint8_t RST, uint8_t BUSY,
                       uint32_t TXEN, uint32_t RXEN, SPIClass& spi = SPI);

  size_t max_message_length;
  String call_sign;

  void setCallSign(String sign);
  bool init(float freq);  //< Uses default LoRaConfig
  bool init(float freq, const LoRaConfig& config);
  bool setTxPower(int8_t chipPowerDbm);
  bool send(const uint8_t* buf, uint8_t len = 32, bool send_call_sign = false);
  size_t recv(uint8_t* buf, uint8_t len, uint32_t timeoutMs);
  size_t recv(uint8_t* buf, uint8_t len);
  bool available();

  // RSSI (dBm) / SNR (dB) of the last received packet.
  float lastRssi();
  float lastSnr();

private:
  static void onDio1();
  static volatile bool packet_received;

  bool startReceive();

  Module module;
  SX1268 radio;
  uint32_t txen_pin;
  uint32_t rxen_pin;
};
