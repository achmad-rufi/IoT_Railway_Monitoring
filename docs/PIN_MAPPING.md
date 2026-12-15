# Pin Mapping Snapshot

## ESP32-S3 Controller

| Function | GPIO |
|---|---:|
| Strain Gauge 1 analog output | 6 |
| Strain Gauge 2 analog output | 7 |
| DS3231 SDA | 4 |
| DS3231 SCL | 5 |
| MicroSD CS | 10 |
| MicroSD MOSI | 11 |
| MicroSD SCK | 12 |
| MicroSD MISO | 9 |
| UART TX to HTIT-TX | 16 |
| UART RX from HTIT-TX (optional) | 17 |
| Button in aggregate firmware | 15 |

Controller UART wiring for one-way data:
- Controller GPIO16 (TX) → HTIT-TX GPIO18 (RX)
- Controller GND → HTIT-TX GND

## HTIT Tracker V1.2 SX1262

| Function | GPIO |
|---|---:|
| SX1262 NSS | 8 |
| SX1262 DIO1 | 14 |
| SX1262 RESET | 12 |
| SX1262 BUSY | 13 |
| SPI SCK | 9 |
| SPI MISO | 11 |
| SPI MOSI | 10 |
| VEXT control (used in some sketches) | 3 |
| GPS RX (used in GPS sketches) | 33 |
| GPS TX (used in GPS sketches) | 34 |
| Controller UART RX on TX tracker | 18 |
| Controller UART TX on TX tracker (optional) | 17 |

## Proposed DS3231 connection on HTIT-RX

| DS3231 | HTIT-RX |
|---|---|
| SDA | GPIO4 |
| SCL | GPIO5 |
| VCC | 3.3 V, subject to module compatibility |
| GND | GND |

GPIO4/5 are proposed because they do not overlap the listed SX1262 pins. Confirm the exact board revision and any onboard peripheral conflicts before wiring. ESP32-S3 GPIOs are not 5 V tolerant; ensure I2C pull-ups do not pull SDA/SCL to 5 V.
