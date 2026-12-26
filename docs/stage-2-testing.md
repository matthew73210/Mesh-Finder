# Stage 2T · T096 hardware checkpoint

The Stage 2 foundation is a receive-only application. It runs stand-alone and uses a USB serial console for this hardware check. After a serial terminal opens the port, the device prints one status line every five seconds. The application does not print packet contents.

1. Connect the T096 using a USB data cable and double-tap its reset button. Record the bootloader drive name and the Board-ID or version from `INFO_UF2.TXT`, if present.
2. Copy the Mesh-Finder Zephyr Stage 2 `.uf2` to the T096 bootloader drive. Wait for the drive to disappear and the device to restart.
3. Open the new USB serial port at 115200 baud. On macOS, `ls /dev/cu.usbmodem*` can locate it, and `screen /dev/cu.usbmodemYOURPORT 115200` opens it. Collect 30–60 seconds of output.
4. If you have another MeshCore node operating on the same radio profile, send an advert during the capture and note when you sent it. The foundation listens at 869.618 MHz, 62.5 kHz bandwidth, SF8, CR 4/5, private sync word. The sender is optional for the basic boot check.
5. Paste the output and observations into [local results.md](../results.md) and tell me when the file is ready. If the device fails to reboot or no serial port appears, record the observed behaviour in that file.

The normal boot result is `mode=rx-only ready=1 config=0 rx=0`. The `frames` counter can stay at zero on a quiet channel. With a matching sender, a rising count and the last-frame RSSI and SNR show that the board is receiving LoRa traffic. I will review the actual log for boot, configuration, receiver startup, and reception before closing Stage 2T.

## Result · PASS

The operator reported a successful UF2 flash and serial enumeration. The console output identifies Zephyr 4.4.2 at `d3802faa1ae4`. All 42 status lines over 205.029 seconds reported `ready=1 config=0 rx=0`, with 5.000–5.001 seconds between lines and no uptime reset in the capture.

| First reported at uptime | Frame count | Frame length | RSSI | SNR |
| ---: | ---: | ---: | ---: | ---: |
| 150.300 s | 1 | 138 bytes | −12 dBm | +12 dB |
| 175.304 s | 2 | 116 bytes | −13 dBm | +13 dB |
| 205.309 s | 3 | 37 bytes | −12 dBm | +12 dB |

These are status-report times. The operator transmitted adverts and messages from a nearby MeshCore modem during the test, and the counter increases verify LoRa PHY reception. Exact transmission timestamps and settings, board revision, and bootloader details were unrecorded. Packet attribution, MeshCore decoding, GNSS, and RF metric calibration remain unverified.
