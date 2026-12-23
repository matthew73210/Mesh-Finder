# Stage 3 · GNSS and RF acquisition

The T096 captures a receive timestamp, packet RSSI in dBm, SNR in dB, and frame length for each CRC-valid LoRa frame. It reads both metrics from the completed SX1262 receive before re-arming. The current receive time is the monotonic millisecond clock when the application polls the asserted RX interrupt line. It includes polling and scheduler latency. [RadioLib SX126x API](https://jgromes.github.io/RadioLib/class_s_x126x.html)

The UC6580 runs continuously at 115200 baud on `Serial1`. Its TX is wired to MCU RX P0.23 and its RX to MCU TX P0.25. The firmware follows the pinned core's RX-first `setPins` API and the schematic. It enables the shared peripheral rail and the active-low GNSS enable. [T096 V0.2 schematic](https://resource.heltec.cn/download/Mesh_Node_T096/Schematic/Mesh_Node_T096_V0.2.pdf) · [Pinned UART implementation](https://github.com/meshcore-dev/Adafruit_nRF52_Arduino/blob/d541301665b40959682252911e57b11df3ee651a/cores/nRF5/Uart.cpp)

## Fix association

- The bounded UART parser validates the NMEA checksum and takes position, fix quality, satellites, HDOP, and UTC time of day from one GGA sentence. It accepts the documented single-point, differential, and RTK fix codes (1, 2, 4 and 5). It rejects missing or out-of-range fields and ignores unrelated or corrupt sentences. [Unicore GGA specification](https://en.unicore.com/uploads/file/UFirebirdII%20Series%20Protocol%20Specification_EN_R1.5.pdf#page=18)
- A fix can tag a packet if the receiver had already processed the fix when handling the frame and the fix is at most 2.5 seconds old on the monotonic clock. A checksum-valid GGA with no usable fix clears eligibility immediately. A quiet receiver ages out. The 2.5-second limit is provisional until GNSS output timing and motion are measured on hardware.
- The app retains the latest observation in RAM and counts received, rejected, and GNSS-tagged frames. RF-only observations have an explicit absent-fix flag. UTC comes from the GNSS sentence and stores milliseconds since midnight. Receive time and fix age use the local clock. The GNSS timestamp has no date and the receive timestamp is not PPS-synchronised.
- Acquisition runs on the T096 without a host. When USB diagnostics are open, a five-second status update shows the counters and latest observation. A tagged observation includes coordinates in signed millionths of a degree and HDOP in hundredths. Persistent survey storage is scheduled for Stage 6.

## Validation

- The standalone T096 image compiled with the Stage 2 toolchain and linked at `0x26000`. It uses 92,780 bytes of flash and 10,340 bytes of static RAM. The app call sites use reception and packet-status APIs and leave the RF front end in receive mode.
- A temporary native host harness passed under AddressSanitizer and UndefinedBehaviorSanitizer. It exercised signed and zero coordinates, checksum failure, malformed and oversized input, fix loss and expiry, clock wrap, queued GNSS data at RX, consecutive frame metrics, bad CRC, and RF-only acquisition.
- No T096 was connected. Physical tests still need to verify UART output, cold start and fix loss, packet RSSI/SNR, and timing under back-to-back receptions. The build emitted dependency warnings from RadioLib and the same bare-metal syscall-stub advisories as Stage 2.
