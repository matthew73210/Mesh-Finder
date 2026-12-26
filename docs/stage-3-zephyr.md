# Stage 3 · T096 GNSS, packet measurements, and display

The firmware runs on the T096 without a host and remains receive-only. The screen refreshes every second with radio state, GNSS state or satellite count, received frame count, and the last frame's RSSI and SNR. It uses the native ST7735S-compatible driver and Zephyr character framebuffer. The small monochrome adapter and panel configuration come from the pinned T096 reference and keep their original licence notices. [Pinned ZephCore T096 board and panel](https://github.com/liquidraver/ZephCore/blob/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore/boards/nrf52840/heltec_t096/heltec_t096_nrf52840.dts)

## Acquisition

- The UC6580 runs on Zephyr's generic NMEA driver at UART0 115200 baud. MCU RX is P0.23 and TX is P0.25. Zephyr publishes GNSS data after matching checksum-validated GGA and RMC messages by their UTC fix time. Mesh-Finder timestamps publication with uptime and accepts a GNSS or differential fix with usable coordinates, quality, and satellites. [Pinned Zephyr matcher](https://github.com/nrfconnect/sdk-zephyr/blob/d3802faa1ae4b60a4434cd87329bd100164d8a91/drivers/gnss/gnss_nmea0183_match.c)
- Each accepted LoRa callback captures frame size, packet RSSI in dBm, SNR in dB, and monotonic receive time before the driver resumes listening. The stock NCS backend supplies integer metrics and rejects reported CRC errors. These observations measure PHY reception. MeshCore payloads and physical transmitter identity are outside this stage.
- A packet gets the latest eligible fix if it had already been published and its age is at most 2,500 ms. A reported loss of fix or an expired fix leaves subsequent observations RF-only. Tagged packet lines show latitude and longitude in nanodegrees, HDOP in thousandths, satellite count, fix quality, UTC milliseconds since midnight, and fix age. Uptime-based receive and fix timestamps reflect callbacks, without PPS synchronisation.
- The latest observation and counters are in RAM. The diagnostic queue holds 32 packet records and counts overflow as `console_drops`. With a terminal open, the console prints packet metadata and a five-second status line. Packet contents are discarded and persistent storage is scheduled for Stage 6.

## Build and verification

Follow the [Stage 2 NCS build instructions](stage-2-zephyr.md#build) with a fresh build directory. This build uses NCS v3.4.3 and the same T096 application partition. The delivered UF2 is `build/stage-3/Mesh-Finder-T096-zephyr-stage3.uf2`.

The firmware compiled with 84,360 bytes of flash and 26,364 bytes of static RAM. The generated UF2 uses family `0xADA52840`, writes only `0x26000–0x3A9FF`, and matched all 84,352 Intel HEX data bytes. Host tests exercised packet association, RF-only records, fix-age boundaries, fix loss and recovery, valid zero coordinates, and uptime beyond 32 bits under AddressSanitizer and UndefinedBehaviorSanitizer. NCS reports experimental GNSS and MIPI-DBI options and the known nRF52840 duplicate-address Devicetree warnings. See the [physical capture results](#stage-3t-result) for hardware validation.

## Hardware test

1. Double-tap reset, copy the Stage 3 UF2 to the T096 bootloader drive, and wait for the device to restart.
2. Open the serial port at 115200 baud and note what the panel displays. Record any blank screen or error in [local results.md](../results.md).
3. Let the T096 acquire a GNSS fix under open sky. Capture a few status lines before and after the first fix. Look for `gnss=fix` in the console and a satellite count on the screen. If a fix never appears, record your sky conditions and how long you waited.
4. Trigger a known sender during capture if available. Use the same profile as Stage 2T (869.618 MHz, 62.5 kHz bandwidth, SF8, CR 4/5, private sync word). If possible, receive a frame before the fix and another after it. Look for a rising RX count, RSSI/SNR on screen, and a `packet=` line with `tagged=1` after the fix.
5. Paste the output and screen observations into [local results.md](../results.md) and tell me when the file is ready. Keep the fix age and quality fields if you redact coordinates.

## Stage 3T result

**Stage 3T passed for GNSS, RF, and basic display operation.** The captured output contains 40 status lines over 197.255 seconds. All report `ready=1 config=0 rx=0 screen=0 console_drops=0`, and uptime increases throughout the capture.

- Frame counters rose from 2 to 12 and tagged counters from 2 to 10. The ten packet lines report RSSI from −62 to −19 dBm and SNR from −2 to +14 dB.
- All eight newly tagged packets have fix ages of 158–960 ms, within the 2,500 ms limit. The capture shows fix acquisition, loss, and recovery. Packets 11 and 12 arrived during a no-fix interval and retained their RF metrics without coordinates.
- The display path returned success throughout the capture, and the operator confirmed the screen worked. The operator also reported slow fix acquisition and quick fix loss. The capture shows fix loss and recovery, but it starts after boot and cannot establish time to first fix. The requested packet and satellite detail screens are tracked in Stage 8.
