# System Architecture

## Intended data path

```text
Strain Gauge 1 ─┐
                ├─> ESP32-S3 Controller ─UART─> HTIT Tracker TX / SX1262
Strain Gauge 2 ─┘          │                         │
                           ├─ DS3231 RTC              │ LoRa P2P
                           └─ MicroSD CSV             ▼
                                               HTIT Tracker RX / SX1262
                                                        │
                                                        ├─ Serial Monitor
                                                        └─ Serial Plotter
```

## Controller responsibilities

- Sample two analog channels.
- Use DS3231 as the wall-clock reference.
- Log measurements to MicroSD.
- Aggregate samples into packets or records.
- Send the data to the HTIT-TX over UART.

## HTIT-TX responsibilities

- Receive the Controller data over UART.
- Validate/parse the incoming data according to the selected protocol.
- Transmit it using the SX1262.
- Optionally attach GPS information if that protocol generation is selected.

## HTIT-RX responsibilities

- Receive LoRa packets.
- Validate packet integrity and parse the matching protocol.
- Display SG1 and SG2 data.
- Record receive time and link statistics.

## Measurement and safety boundary

This is a telemetry prototype. It is not a certified railway signalling or crossing-control system. Any real railway deployment requires independent safety engineering, fail-safe design, hazard analysis, redundancy, and applicable railway standards.
