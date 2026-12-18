# Heltec HTIT-WSL_V3 LoRa receiver

Receiver firmware for the Heltec Wireless Stick Lite V3 (ESP32-S3 + SX1262), as a USB-serial replacement for the Makerfabs SenseLora Lora Receiver v1.0.

## Radio configuration

The sketch uses the requested settings:

| Setting | Value |
| --- | ---: |
| Frequency | 868.0 MHz |
| Bandwidth | 125.0 kHz |
| Spreading factor | 12 |
| Coding rate | 4/6 |
| Transmit power setting | 20 dBm |
| Preamble length | 8 symbols |
| Gain | 0 (automatic RX gain on SX1262) |

The settings must match the transmitting nodes. `GAIN` is retained for parity with the previous radio configuration; SX1262 receive gain is automatic and this sketch does not apply a manual gain value. This receiver only listens, so the output power parameter has no effect on received packets.

## Build and flash with Arduino IDE

1. Install the Arduino IDE.
2. In **File → Preferences**, add this Espressif ESP32 board manager URL: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
3. In **Tools → Board → Boards Manager**, install **esp32 by Espressif Systems**. Select **ESP32S3 Dev Module** under **Tools → Board → esp32**.
4. In **Tools → Manage Libraries**, install **RadioLib by Jan Gromes**.
5. Open `Heltec_HTIT_WSL_V3_Receiver/Heltec_HTIT_WSL_V3_Receiver.ino`, connect the board by USB-C, choose its port, and click **Upload**.
6. Open **Tools → Serial Monitor** at 115200 baud to inspect packets.

If upload fails, hold the PRG button while pressing and releasing RST, then retry. Select the board's USB serial port again if it changed.

The sketch uses the board's internal SX1262 pins (NSS 8, SCK 9, MOSI 10, MISO 11, reset 12, busy 13, DIO1 14). It configures the board's 1.8 V TCXO and DIO2 controlled RF switch, and initializes the radio on the private LoRa sync word. If the SenseLora receiver used a different sync word or a different packet encoding, configure the transmitters and receiver to agree before deployment.

## Xtatech bridge connection

The firmware writes each received packet as one newline terminated line at 115200 baud. For JSON packets it adds or replaces the `rssi` field using `radio.getRSSI()` (dBm measured by this receiver), while preserving the node ID and measurement fields used by the bridge and Home Assistant. Non-JSON payloads are passed through unchanged. Every 30 seconds it also writes a `#RXSTAT` JSON diagnostic line containing radio state, packet count, restart count, last RSSI/SNR, and uptime. The bridge consumes these lines for receiver health but does not publish them as sensor packets. Connect this receiver to the bridge host by USB and keep `serial.baud: 115200`; configure `serial.port` to the board's stable `/dev/serial/by-id/...` path if automatic selection finds another serial device first.

Status and error lines start with `#`. Radio initialization and receive-mode errors are retried by the board; the Pi bridge does not reboot the host just because a sensor is quiet. If `radio_restarts` keeps increasing, check power, radio settings, and firmware/library compatibility.

## Compatibility notes

- The LoRa PHY settings and sync word must match every transmitter.
- The firmware assumes transmitters send UTF-8 JSON in each LoRa packet, as expected by the current bridge payload flow. It does not decode a proprietary Makerfabs binary packet format.
- Keep the correct 868 MHz antenna connected. Regional frequency and transmit power limits apply; ensure the transmitter's 20 dBm setting is permitted for your deployment and antenna.
