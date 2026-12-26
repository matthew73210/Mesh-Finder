# Stage 6 · GPS detail and persistent measurement history

## On the T096

Tap **USER** to cycle through Nodes, RF/GNSS, **GPS**, **GPS position**, **GPS motion**, **Satellites**, **Packets**, and, during tracking, **Tracker**. The next tap returns to Nodes. Hold USER from Nodes to open Actions. On **Satellites**, hold USER and release to advance to the next satellite. A short press continues to Packets.

- **GPS** shows fix state, receiver fix type and quality, satellites used and visible, HDOP, and time to first valid fix since boot.
- **GPS position** shows latitude, longitude, altitude above mean sea level, and UTC time. **GPS motion** shows speed, course, geoid separation, and UTC date.
- **Satellites** shows constellation, PRN, C/N₀, elevation, azimuth, and tracking status from recent GSV reports. The receiver can report satellites in view while still searching for a fix. When no recent satellite list is available, the screen shows **No recent GSV**.
- **Packets** shows the current boot's received packet count, saved history count, and the most recent packet's size, RSSI, SNR, and GPS tag status.

The GPS pages report the existing receiver's output. A fix is still required to tag an observation with position. Stage 6.3 tracks the acquisition issue and compares the current build with the working reference firmware. [Stage 6.3 GNSS investigation](stage-6.3-gnss.md)

## Field menu

| Screen | Tap USER | Hold USER and release |
| --- | --- | --- |
| Nodes | Next status page | Open **Actions** with **Ping repeater** highlighted |
| Actions | Move through **Discover**, **Ping repeater**, **Track repeater**, **Sleep**, and **Back to Nodes** | Run or open the highlighted action |
| Repeaters | Move through the list or highlight **Back to Actions** | Open the highlighted repeater's confirmation screen or go back |
| Ping confirmation | Cancel and return to the same selection | Send a ping to the displayed repeater |
| Track confirmation | Cancel and return to the same selection | Start tracking the displayed repeater |
| Tracker | Return to Nodes | Stop the tracker |

Wait for the prompt to change before releasing a hold. The repeater list shows three rows at a time with a cyan highlight, visible key prefixes, and a list position when the radio is ready. The confirmation screen includes the repeater name and a longer key fingerprint. Its selection stays tied to the full key as new adverts reorder the Nodes list. Amber marks TX cooldown and green marks a completed hold. Idle action screens return to the last status page after 10 seconds by default. Change the timeout from Bluetooth with `menu-timeout <seconds>`.

The Tracker page shows the chosen repeater, time to the next eligible ping, and the most recent matched reply's RSSI and SNR. The first ping can send as soon as the radio is eligible. The tracker sends on a 20-second cadence when the radio is free. Recent reception, another pending exchange, or a radio error can delay a ping. Delayed pings do not accumulate. The 60-second cooldown applies to manual discovery and ping commands. Tracking continues while browsing other pages or with Bluetooth disconnected. Stop it by holding USER on Tracker, choosing **Stop tracker** in Actions, or sending `tracker-stop` over Bluetooth. Sleep and reboot end the tracking session. Replies use the same persistent history as manual pings.

The common header displays measured battery voltage every five seconds, or dashes when unavailable. The console reports the same reading in millivolts. The SAADC uses P0.03/AIN1, the 390 kΩ / 100 kΩ divider, and switched enable on P1.15. [Heltec V0.2 schematic](https://resource.heltec.cn/download/Mesh_Node_T096/Schematic/Mesh_Node_T096_V0.2.pdf)

## Bluetooth and USB serial

Open Bluefruit Connect → **Mesh-Finder T096** → **UART**. Use ASCII mode and insert a newline with Return before sending each command.

After a walk, connect the running T096 with a data-capable USB cable and open its serial port at **115200 baud** with DTR enabled. Connecting USB and opening the port leaves the measurement flash intact. The same read-only commands work over USB, including `history` for wired export and `nodes` for the current node list. Copy or save the terminal output on the computer. The circular log replaces the oldest sector only when it needs space for new measurements. [Zephyr USB CDC ACM](https://docs.zephyrproject.org/latest/connectivity/usb/device_next/cdc_acm.html)

| Command | Output |
| --- | --- |
| `data` | One export containing the current GPS status, available position, battery voltage, storage status, satellite and node lists, and all retained packet measurements. |
| `gps` | Fix state, fix age, TTFF, satellite counts, HDOP, navigation data when valid, and RX, tagged, and stored counts. |
| `gnss`, `gnss raw` | Stage 6.3 receiver identity, active signal mask, sentence counters and a bounded raw NMEA snapshot. `gnss recheck` requests a fresh read of the active mask. |
| `satellites` | Up to eight visible-satellite entries. If `satellites_end` reports more, send `satellites <next>`. Entries can change between pages as the receiver publishes new reports. |
| `history` | First eight retained measurement records, oldest first. Send `history <after>` with the cursor in `history_end` for the next page. A response with `count=0` is the end of the current log. |

Coordinates use nanodegrees in console output and altitude uses millimetres. `history_fix` contains GPS data only for packets tagged with a fresh fix at reception. `history_discovery` reports the remote SNR in quarter-dB units. The ordinary `history` line carries the T096's local RSSI and SNR.

For a complete field capture, send `data` once and wait for `data_end status=ok`. Each saved packet has a `history` row. A row with `tagged=1` is followed by a matching `history_fix` with that record ID. A row with `tagged=0` had no fresh fix at reception. The export ends at the newest record ID that existed when you sent the command. New packets continue to be recorded during the export. If the history rotates before an older record is read, the export reports `status=incomplete`. The console keeps connection and action messages. Routine packet and five-second status output are quiet by default.

## Storage behavior

Every queued LoRa observation is eligible for storage, including RF-only packets, even when Bluetooth is disconnected. Each record contains receive time, packet length, local RSSI/SNR, GPS fix data when fresh, and a stable record ID. The boot ID identifies the sequence at boot, since packet numbers and receiver uptime restart. Recognised signed adverts, discovery replies, and targeted ping replies retain the associated full node key and route evidence. Raw packet payloads are discarded after processing. Repeater discovery responses retain claimed identity evidence, and route evidence stays with the record for later attribution.

The 64 KiB survey partition spans `0xc0000–0xcffff`. It sits outside the linked application and leaves the existing settings, filesystem, and bootloader partitions in place. Zephyr's Flash Circular Buffer stores fixed-width, versioned records with checksums. As capacity is reached, it rotates the oldest flash sector, keeping roughly 500 recent records. Committed measurements survive reboot and System OFF, and incomplete record writes are skipped on recovery. Storage initialization or append errors are reported in the periodic `storage` line. The display and receive loop can continue if storage initialization fails. [Zephyr FCB API](https://docs.zephyrproject.org/latest/doxygen/html/group__fcb__api.html)

## Stage 6T test

1. Flash `build/stage-6/Mesh-Finder-T096-zephyr-stage6.uf2` and connect from the iPhone. Confirm `stage=6`, `controls=picker`, and `storage init=0`.
2. Tap through the GPS and Packets pages. Capture the display state and `gps` output. If satellites are available, try holding USER on Satellites and send `satellites`.
3. Receive several LoRa frames. Send `history` and keep the first page and its cursor. If the T096 has a fix, check that a tagged record has a matching `history_fix` line. An RF-only record is enough to test persistence.
4. Connect USB serial and run `history` there. Check the same record IDs and metrics. Sleep and wake or reboot the T096, then run `history` again. Check that new records continue from the earlier IDs.
5. Hold USER from Nodes and open the repeater list. With multiple repeaters, check the selection highlight, key prefixes, and wraparound. Open a confirmation page and tap to cancel. Confirm a known target and compare its displayed key with the Bluetooth `ping_target` entry.
6. Choose **Track repeater** and confirm a known target. Capture two `ping_target ... via=tracker t_ms=...` lines with the same key and about 20 seconds between transmissions on a quiet channel. Check the countdown, matched reply metrics, and history. Stop during the next countdown and verify that no further tracker pings are sent. Check that sleep and wake end the session.
7. Add the results to [local results.md](../results.md).

## Stage 6T results

**Partial pass.** The field report confirms the status, GPS, individual satellite, Packets, storage-counter, and Actions displays, plus LoRa reception, RSSI/SNR display, and the transmit countdown. The Packets page showed RX 6, 22 stored, and a 22-byte RF-only packet at −65 dBm and −3 dB. The status page showed RX 4 and −52 dBm with +6 dB SNR. The operator closed the earlier RSSI concern after clarifying antenna orientation and movement.

The later console verifies `storage init=0 records=22 errors=0`, and `history` returned eight RF-only records with discovery evidence and cursor 8. IDs 1–4 belong to boot ID 1 and IDs 5–8 belong to boot ID 5, with packet numbering restarting at the boot boundary. That demonstrates retained records from two boots and continued record IDs across those records. A paired readback before and after a deliberate sleep and reboot, per-packet counter growth, USB/BLE equivalence, and GPS-tagged history remain open. The capture reported zero console drops.

GNSS position acquisition failed despite satellite visibility. The detailed satellite readings, reference comparison, and controlled hardware checks are recorded in the GNSS investigation. Multi-target picker confirmation, the 20-second tracker, circular page rotation, and physical battery voltage accuracy still need a retest. · [GNSS investigation](stage-6-gnss.md)

## Stage 6 closeout

Stage 6 is accepted with field follow-ups. The standard image uses the official Zephyr generic GNSS driver. The operator confirmed a live fix after about 45 seconds and correct Course Over Ground while moving. [GNSS field result](stage-6.3-gnss.md#native-driver-field-result)

The final USB `data` snapshot completed with `status=ok records=108 expected=108 rc=0`. It exported IDs 1–108 across nine boots. All 25 historical GPS-tagged records had matching fix IDs. The snapshot began before the new fix. Storage reported zero errors and the current boot had no new packets or nodes in the export. The operator was too far from the node to choose it, so this run did not exercise the picker or position estimate with an in-range target.

The operator also reported that the unit became unresponsive after roughly 20 minutes idle. It is an open reliability issue with no capture at the time of the lockup. USER Sleep is an explicit action. Device idle alone does not explain the reported behavior. Paired iPhone BLE and USB readback across deliberate sleep or reboot remains a separate hardware follow-up.

**History is circular.** The 64 KiB flash partition discards the oldest sector when it needs space, keeping roughly 500 recent packets, with or without GPS tags. The simulated NOR check verified rotation, pagination of 530 retained records and recovery from an interrupted append. The latest hardware export held 108 records, below capacity. Survey history persists across reboot. The tracker’s separate position estimator keeps up to 24 samples in RAM for the current tracking session. [Flash rotation code](../firmware/src/history.c#L146) · [Tracker sample ring](../firmware/src/tracker_position.c#L157)

The native fix, COG and history readback support progressing to Stage 7. The in-range tracker and idle reliability checks remain open for field testing.

## Build and verification

The standalone firmware builds for `heltec_t096` with pinned nRF Connect SDK v3.4.3. See the [standalone build instructions](stage-2-zephyr.md#build). A host test using Zephyr FCB with simulated NOR flash verified a torn append, restart, signed-coordinate and metric round trips, ring rotation, and cursor pagination. Physical GPS screens, storage, and sleep/reboot persistence await Stage 6T.

The original Stage 6 build used 245,008 bytes of application flash and 85,700 bytes of RAM. Its UF2 SHA-256 was `a9ce367786a9d53d01ded10e08330a8c9401d8d1c90d16780815320f8cde0644`.

The color UI build uses the T096's native ST7735 RGB565 display driver and Zephyr font assets. Host checks covered three repeater rows, selection identity after node reordering, cancel and Back navigation, idle return, and RGB565 frame bounds. The build used 245,068 bytes of application flash and 118,276 bytes of RAM. The 490,496-byte UF2 matches the application HEX and writes to `0x26000–0x61dff`, below the survey partition. SHA-256 is `f8bce3989a3921634262b13d73dfb06518726bb0f9d08f9af998dc342963ed43`. Physical TFT colors and USB export await Stage 6T.

The initial tracker build uses 246,588 bytes of application flash and 118,340 bytes of RAM. The 493,568-byte UF2 matches the application HEX and writes to `0x26000–0x623ff`, below the survey partition. SHA-256 is `58b13e692ed964e8398fcf6f2739d18a25406c4d75e4953600b7ec164bfb3336`. Sanitized host checks covered tracker selection, cancellation, target retention across table reordering and eviction, 10-second retry timing, shared transmit cooldown, receive guard, and stop.

The corrective build uses 252,184 bytes of application flash and 119,812 bytes of RAM. The 504,832-byte UF2 matches the application HEX and writes to `0x26000–0x639ff`, below the survey partition. SHA-256 is `e849aaae056db18e02fbea3874ea4bc513bed77d90e45c2db4b4f84e2e331227`. Host checks passed for the 10-second schedule, receive guard, separate manual cooldown, tracker cancellation and stop, and circular main-page navigation.
