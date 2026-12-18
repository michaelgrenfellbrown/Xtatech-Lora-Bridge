#include <Arduino.h>
#include <cctype>
#include <cstring>
#include <SPI.h>
#include <RadioLib.h>

// Heltec HTIT-WSL_V3 (ESP32-S3 + SX1262) onboard radio wiring.
static constexpr int PIN_LORA_NSS = 8;
static constexpr int PIN_LORA_SCK = 9;
static constexpr int PIN_LORA_MOSI = 10;
static constexpr int PIN_LORA_MISO = 11;
static constexpr int PIN_LORA_RST = 12;
static constexpr int PIN_LORA_BUSY = 13;
static constexpr int PIN_LORA_DIO1 = 14;

// Must match the transmitting sensor firmware exactly.
static constexpr float FREQUENCY = 868.0;
static constexpr float BANDWIDTH = 125.0;
static constexpr uint8_t SPREADING_FACTOR = 12;
static constexpr uint8_t CODING_RATE = 6;  // Coding rate 4/6.
static constexpr int8_t OUTPUT_POWER = 20;
static constexpr uint16_t PREAMBLE_LEN = 8;
static constexpr uint8_t GAIN = 0;  // SX1262 uses automatic RX gain; kept for config parity.

SPIClass radioSpi(FSPI);
Module radioModule(PIN_LORA_NSS, PIN_LORA_DIO1, PIN_LORA_RST, PIN_LORA_BUSY, radioSpi);
SX1262 radio(&radioModule);
volatile bool packetReceived = false;
bool radioReady = false;
uint32_t receivedPackets = 0;
uint32_t radioRestarts = 0;
uint32_t lastPacketMs = 0;
uint32_t lastStatusMs = 0;
uint32_t lastRadioRestartMs = 0;
float lastRssi = 0;
float lastSnr = 0;

void onPacketReceived() {
  packetReceived = true;
}

int beginRadio() {
  int state = radio.begin(FREQUENCY, BANDWIDTH, SPREADING_FACTOR,
                          CODING_RATE, RADIOLIB_SX126X_SYNC_WORD_PRIVATE,
                          OUTPUT_POWER, PREAMBLE_LEN, 1.8, false);
  if (state == RADIOLIB_ERR_NONE) {
    radio.setDio2AsRfSwitch(true);
    radio.setDio1Action(onPacketReceived);
    state = radio.startReceive();
  }
  return state;
}

void printReceiverStatus() {
  const uint32_t now = millis();
  const uint32_t lastPacketAge = lastPacketMs ? (now - lastPacketMs) / 1000 : 0xFFFFFFFFUL;
  Serial.printf("#RXSTAT {\"radio_ok\":%s,\"uptime_s\":%lu,\"rx_packets\":%lu,\"radio_restarts\":%lu,\"last_packet_age_s\":%lu,\"last_rssi_dbm\":%.1f,\"last_snr_db\":%.1f}\n",
                radioReady ? "true" : "false",
                static_cast<unsigned long>(now / 1000),
                static_cast<unsigned long>(receivedPackets),
                static_cast<unsigned long>(radioRestarts),
                static_cast<unsigned long>(lastPacketAge),
                lastRssi, lastSnr);
}

void addRadioRssi(String &packet, float rssiDbm) {
  packet.trim();
  const int objectStart = packet.indexOf('{');
  const int objectEnd = packet.lastIndexOf('}');
  if (objectStart != 0 || objectEnd != static_cast<int>(packet.length()) - 1) {
    return;  // Preserve non-JSON payloads as received.
  }

  const char *rssiKeys[] = {"\"rssi\"", "\"RSSI\"", "\"Rssi\""};
  for (const char *key : rssiKeys) {
    const int keyPos = packet.indexOf(key);
    if (keyPos < 0) continue;

    const int colon = packet.indexOf(':', keyPos + strlen(key));
    if (colon < 0 || colon > objectEnd) continue;
    int valueStart = colon + 1;
    while (valueStart < objectEnd && isspace(static_cast<unsigned char>(packet[valueStart]))) {
      ++valueStart;
    }
    int valueEnd = valueStart;
    while (valueEnd < objectEnd && packet[valueEnd] != ',' && packet[valueEnd] != '}') {
      ++valueEnd;
    }
    packet = packet.substring(0, valueStart) + String(rssiDbm, 1) + packet.substring(valueEnd);
    return;
  }

  const String field = String("\"rssi\":") + String(rssiDbm, 1);
  if (objectEnd > objectStart + 1) {
    packet = packet.substring(0, objectEnd) + "," + field + packet.substring(objectEnd);
  } else {
    packet = packet.substring(0, objectEnd) + field + packet.substring(objectEnd);
  }
}

void setup() {
  Serial.begin(115200);
  const uint32_t serialWaitStarted = millis();
  while (!Serial && millis() - serialWaitStarted < 3000) {
    delay(10);
  }

  radioSpi.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  const int state = beginRadio();
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("# SX1262 init failed: %d\n", state);
    radioReady = false;
    lastRadioRestartMs = millis();
  } else {
    radioReady = true;
  }

  // Status lines begin with #; packet lines are forwarded unchanged to the bridge.
  Serial.println("# HTIT-WSL_V3 LoRa receiver ready (868 MHz)");
  printReceiverStatus();
  lastStatusMs = millis();
}

void loop() {
  const uint32_t now = millis();
  if (now - lastStatusMs >= 30000) {
    printReceiverStatus();
    lastStatusMs = now;
  }

  if (!radioReady) {
    if (now - lastRadioRestartMs >= 10000) {
      lastRadioRestartMs = now;
      ++radioRestarts;
      const int state = beginRadio();
      radioReady = state == RADIOLIB_ERR_NONE;
      if (!radioReady) Serial.printf("# SX1262 restart failed: %d\n", state);
      else Serial.println("# SX1262 radio recovered");
    }
    delay(2);
    return;
  }

  if (!packetReceived) {
    delay(2);
    return;
  }

  packetReceived = false;
  String packet;
  const int state = radio.readData(packet);
  if (state == RADIOLIB_ERR_NONE && packet.length() > 0) {
    lastRssi = radio.getRSSI();
    lastSnr = radio.getSNR();
    addRadioRssi(packet, lastRssi);
    // Append the receiver-measured RSSI while preserving the other JSON fields.
    Serial.println(packet);
    ++receivedPackets;
    lastPacketMs = millis();
  } else if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("# LoRa receive error: %d\n", state);
  }
  const int receiveState = radio.startReceive();
  if (receiveState != RADIOLIB_ERR_NONE) {
    radioReady = false;
    Serial.printf("# SX1262 restart requested: %d\n", receiveState);
    lastStatusMs = millis();
  }
}
