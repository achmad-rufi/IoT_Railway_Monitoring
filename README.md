# IoT Railway Monitoring – Project Progress

Repository snapshot for the ESP32-S3 strain-gauge monitoring and LoRa telemetry prototype.

> **Status: development snapshot – not yet a verified end-to-end release.**
> The files are organized to preserve the current work and make the next integration steps clear. Do not use this prototype as a railway-crossing safety controller.

## Project objective

Acquire two strain-gauge channels, timestamp and log measurements on an ESP32-S3 Controller, forward measurement data through a Heltec Wireless Tracker V1.2 (ESP32-S3 + SX1262) over LoRa, and inspect the received data on an RX device.

## Repository layout

```text
firmware/
  working/
    CONTROLLER_AGG_50.ino   # Controller with 100 ms sampling, 50-sample aggregation,
                            # DS3231, MicroSD CSV logging, UART output
    HTIT_TX_AGG.ino         # HTIT transmitter: UART line input, GPS enrichment,
                            # LoRa transmission
  reference/
    lora921_legacy_combined_TX_RX.ino
    CONTROLLER_220B_RTC_SD_UART_snapshot.txt
    HTIT_TX_220B_UART_LORA_snapshot.txt
    CONTROLLER_ESP32S3_earlier_snapshot.txt
hardware/
  assets/                   # Previously prepared wiring illustrations

docs/
  ARCHITECTURE.md
  PIN_MAPPING.md
  PROTOCOL_AND_INTEGRATION_STATUS.md
  TEST_PLAN.md
```

## Current known hardware

- Controller: ESP32-S3.
- Radio nodes: Heltec Wireless Tracker V1.2 with SX1262.
- RTC: DS3231.
- Storage: MicroSD over SPI.
- Sensors: two strain-gauge amplifier outputs.

## Important software distinction

There are **two protocol generations** preserved in this repository:

1. `working/CONTROLLER_AGG_50.ino` and `working/HTIT_TX_AGG.ino` use newline-terminated ASCII messages. The Controller aggregates 50 samples and sends a `D,...` summary line. The TX parses lines, adds GPS fields to data messages, and transmits the resulting text over LoRa.
2. The `reference/*220B*` snapshots use a binary 220-byte packet containing 50 pairs of `int16_t` samples, a timestamp in seconds, and CRC16. These are older snapshots and are **not wire-compatible** with the ASCII aggregation pair.

Do not mix the two firmware generations. The RX firmware must match whichever protocol is selected for the TX.

## Getting started

1. Read `docs/ARCHITECTURE.md` and `docs/PROTOCOL_AND_INTEGRATION_STATUS.md`.
2. Open the relevant `.ino` file in Arduino IDE.
3. Install the required libraries listed in the source (`RTClib`, `RadioLib`, and `TinyGPSPlus` where applicable).
4. Verify board selection, USB/serial settings, and the exact Tracker V1.2 pinout before uploading.
5. Test Controller peripherals independently before enabling the radio link.

## Current validation status

Previously reported tests include successful MicroSD read/write on the Controller and LoRa communication tests at several hundred metres. The files in this archive have not been compiled together or verified as a complete, synchronized three-node release. See the integration status and test plan documents.
