# Stage 6 · GPS detail and persistent measurement history

## On the T096

Tap **USER** to cycle through Nodes, RF/GNSS, **GPS**, **GPS position**, **GPS motion**, **Satellites**, **Packets**, and **Actions**. On **Satellites**, hold USER and release to advance to the next satellite. A short press continues to Packets.

- **GPS** shows fix state, receiver fix type and quality, satellites used and visible, HDOP, and time to first valid fix since boot.
- **GPS position** shows latitude, longitude, altitude above mean sea level, and UTC time. **GPS motion** shows speed, course, geoid separation, and UTC date.
- **Satellites** shows constellation, PRN, C/N₀, elevation, azimuth, and tracking status from recent GSV reports. The receiver can report satellites in view while still searching for a fix. When no recent satellite list is available, the screen shows **No recent GSV**.
- **Packets** shows the current boot's received packet count, saved history count, and the most recent packet's size, RSSI, SNR, and GPS tag status.

The GPS pages report the existing receiver's output. A fix is still required to tag an observation with position. Investigation of the Stage 4T GNSS regression remains deferred. [GNSS follow-up](../agent/TODO.md#deferred-gnss-regression)

## Field menu

| Screen | Tap USER | Hold USER and release |
| --- | --- | --- |
| Nodes | Next status page | Open **Actions** with **Ping repeater** highlighted |
| Actions | Move through **Discover**, **Ping repeater**, **Sleep**, and **Back to Nodes** | Run or open the highlighted action |
| Repeaters | Move through the list or highlight **Back to Actions** | Open the highlighted repeater's confirmation screen or go back |
| Ping confirmation | Cancel and return to the same selection | Send a ping to the displayed repeater |

Wait for the prompt to change before releasing a hold. The repeater list shows three rows at a time with a cyan highlight, visible key prefixes, and a list position when the radio is ready. The confirmation screen includes the repeater name and a longer key fingerprint. Its selection stays tied to the full key as new adverts reorder the Nodes list. Amber marks TX cooldown and green marks a completed hold. Idle action screens return to the last status page after 10 seconds by default. Change the timeout from Bluetooth with `menu-timeout <seconds>`.

## Bluetooth and USB serial

Open Bluefruit Connect → **Mesh-Finder T096** → **UART**. Use ASCII mode and insert a newline with Return before sending each command.

After a walk, connect the running T096 with a data-capable USB cable and open its serial port at **115200 baud** with DTR enabled. Connecting USB and opening the port leaves the measurement flash intact. The same read-only commands work over USB, including `history` for wired export and `nodes` for the current node list. Copy or save the terminal output on the computer. The circular log replaces the oldest sector only when it needs space for new measurements. [Zephyr USB CDC ACM](https://docs.zephyrproject.org/latest/connectivity/usb/device_next/cdc_acm.html)

| Command | Output |
| --- | --- |
| `gps` | Fix state, fix age, TTFF, satellite counts, HDOP, navigation data when valid, and RX, tagged, and stored counts. |
| `satellites` | Up to eight visible-satellite entries. If `satellites_end` reports more, send `satellites <next>`. Entries can change between pages as the receiver publishes new reports. |
| `history` | First eight retained measurement records, oldest first. Send `history <after>` with the cursor in `history_end` for the next page. A response with `count=0` is the end of the current log. |

Coordinates use nanodegrees in console output and altitude uses millimetres. `history_fix` contains GPS data only for packets tagged with a fresh fix at reception. `history_discovery` reports the remote SNR in quarter-dB units. The ordinary `history` line carries the T096's local RSSI and SNR.

## Storage behavior

Every queued LoRa observation is eligible for storage, including RF-only packets, even when Bluetooth is disconnected. Each record contains receive time, packet length, local RSSI/SNR, GPS fix data when fresh, and a stable record ID. The boot ID identifies the sequence at boot, since packet numbers and receiver uptime restart. Recognised signed adverts, discovery replies, and targeted ping replies retain the associated full node key and route evidence. Raw packet payloads are discarded after processing. Repeater discovery responses retain claimed identity evidence, and route evidence stays with the record for later attribution.

The 64 KiB survey partition spans `0xc0000–0xcffff`. It sits outside the linked application and leaves the existing settings, filesystem, and bootloader partitions in place. Zephyr's Flash Circular Buffer stores fixed-width, versioned records with checksums. As capacity is reached, it rotates the oldest flash sector, keeping roughly 500 recent records. Committed measurements survive reboot and System OFF, and incomplete record writes are skipped on recovery. Storage initialization or append errors are reported in the periodic `storage` line. The display and receive loop can continue if storage initialization fails. [Zephyr FCB API](https://docs.zephyrproject.org/latest/doxygen/html/group__fcb__api.html)

## Stage 6T test

1. Flash `build/stage-6/Mesh-Finder-T096-zephyr-stage6.uf2` and connect from the iPhone. Confirm `stage=6`, `controls=picker`, and `storage init=0`.
2. Tap through the GPS and Packets pages. Capture the display state and `gps` output. If satellites are available, try holding USER on Satellites and send `satellites`.
3. Receive several LoRa frames. Send `history` and keep the first page and its cursor. If the T096 has a fix, check that a tagged record has a matching `history_fix` line. An RF-only record is enough to test persistence.
4. Connect USB serial and run `history` there. Check the same record IDs and metrics. Sleep and wake or reboot the T096, then run `history` again. Check that new records continue from the earlier IDs.
5. Hold USER from Nodes and open the repeater list. With multiple repeaters, check the selection highlight, key prefixes, and wraparound. Open a confirmation page and tap to cancel. Confirm a known target and compare its displayed key with the Bluetooth `ping_target` entry.
6. Add the results to the local field log.

## Build and verification

The standalone firmware builds for `heltec_t096` with pinned nRF Connect SDK v3.4.3. See the [standalone build instructions](stage-2-zephyr.md#build). A host test using Zephyr FCB with simulated NOR flash verified a torn append, restart, signed-coordinate and metric round trips, ring rotation, and cursor pagination. Physical GPS screens, storage, and sleep/reboot persistence await Stage 6T.

The original Stage 6 build used 245,008 bytes of application flash and 85,700 bytes of RAM. Its UF2 SHA-256 was `a9ce367786a9d53d01ded10e08330a8c9401d8d1c90d16780815320f8cde0644`.

The color UI build uses the T096's native ST7735 RGB565 display driver and Zephyr font assets. Host checks covered three repeater rows, selection identity after node reordering, cancel and Back navigation, idle return, and RGB565 frame bounds. The build used 245,068 bytes of application flash and 118,276 bytes of RAM. The 490,496-byte UF2 matches the application HEX and writes to `0x26000–0x61dff`, below the survey partition. SHA-256 is `f8bce3989a3921634262b13d73dfb06518726bb0f9d08f9af998dc342963ed43`. Physical TFT colors and USB export await Stage 6T.
