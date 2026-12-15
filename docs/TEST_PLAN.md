# Integration Test Plan

## Stage 1 – Controller peripherals

- Confirm DS3231 is detected and reports plausible date/time.
- Confirm MicroSD initializes and creates a CSV file.
- Confirm the CSV contains the expected sample rows and values.
- Start with simulation mode; only switch to real sensors after the ADC path is verified.

## Stage 2 – Controller UART

- Connect Controller GPIO16 TX to HTIT-TX GPIO18 RX and connect grounds.
- Confirm baud rate is 115200 on both devices.
- Confirm messages arrive intact, with no truncated or merged lines.

## Stage 3 – LoRa link

- Ensure TX and RX use identical frequency, bandwidth, spreading factor, coding rate, sync word, and preamble settings.
- Confirm RX receives packets and parses the selected protocol correctly.
- Record packet sequence, RSSI, SNR, CRC/error count, and packet loss.

## Stage 4 – RTC and delay measurement

- Set both RTCs to a common reference time before testing.
- Verify clock offset over a sufficiently long period.
- Report RTC-based end-to-end delay only after synchronization error is quantified.
- Independently report packet inter-arrival intervals at RX.
- Calculate LoRa airtime separately from end-to-end delay.

## Stage 5 – Serial Plotter

- Emit only numeric, consistently labelled series lines while in plotter mode, for example `SG1:1234\tSG2:2100`.
- Do not mix diagnostic prose into the plotter stream.
- Use Arduino IDE → Tools → Serial Plotter at 115200 baud.

## Acceptance criteria for initial prototype

- Controller RTC and MicroSD pass independent tests.
- UART data is received intact.
- RX parses the selected protocol and validates integrity where applicable.
- Sequence progression and packet loss are measured over a defined test duration.
- SG1 and SG2 graph correctly in Serial Plotter.
- Delay results clearly identify their measurement method and synchronization limitations.
