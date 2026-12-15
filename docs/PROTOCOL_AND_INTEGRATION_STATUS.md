# Protocol and Integration Status

## A. Current working pair: ASCII aggregation

The files under `firmware/working/` represent the aggregation-based development path.

### Controller (`CONTROLLER_AGG_50.ino`)

- Sampling interval: 100 ms.
- Aggregation: up to 50 samples.
- Data summary includes test ID, packet sequence, sample count, first/last timestamps, average/minimum/maximum for both sensor channels.
- Sends newline-terminated text over UART.
- Uses DS3231 and MicroSD CSV logging.
- Simulation mode is currently enabled in the source (`SIMULATION_MODE true`).

### HTIT-TX (`HTIT_TX_AGG.ino`)

- Receives newline-terminated ASCII over UART.
- Forwards control messages and data messages.
- Appends GPS fields to `D` data messages when a valid GPS fix is available.
- Sends the resulting text over LoRa.
- Current LoRa settings in this file: 923.2 MHz, BW 125 kHz, SF7, CR 4/8, sync word 0x12, power 20 dBm, preamble 12.

**Important:** a matching RX parser for this exact ASCII format must be completed and tested. The older combined RX/TX sketch is not automatically compatible.

## B. Earlier binary packet snapshots

The files with `220B` in their names preserve a separate binary protocol:

- Magic: `0xA55A`.
- Version: 2.
- 50 samples per packet.
- Each sample contains two signed 16-bit values.
- Timestamp: Unix epoch seconds (`uint32_t`).
- Sampling interval: 100 ms.
- CRC: CRC16-CCITT, initial value `0xFFFF`, polynomial `0x1021`.
- Total packet size: 220 bytes.

These snapshots are not compatible with the ASCII aggregation firmware.

## C. Proposed next protocol revision (not yet validated)

A 224-byte binary packet with a `uint64_t` timestamp in milliseconds was discussed as a way to carry finer timestamp resolution. It is only a design proposal until all three devices use the exact same structure and the clocks are synchronized and validated.

A DS3231 reading has one-second resolution. Extending it with a local `millis()` counter provides sub-second interpolation between RTC reads, but does not by itself synchronize the TX and RX clock phases. Therefore, a one-way subtraction of TX and RX timestamps must not be presented as an accurate sub-second radio latency measurement without a synchronization procedure.

## D. Delay metrics to report separately

1. **End-to-end timestamp difference:** RX clock timestamp minus TX clock timestamp. Requires synchronized clocks.
2. **Packet inter-arrival interval:** difference between consecutive local RX arrival timestamps. Does not require TX/RX clock synchronization.
3. **LoRa airtime:** calculated from packet length and LoRa modulation parameters, or measured using radio timing instrumentation.

Do not confuse the 5-second acquisition window (50 samples × 100 ms) with radio transmission delay.
