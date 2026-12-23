# Stage 5 · Active discovery, targeted ping, and sleep

## Test on the iPhone

1. Flash `build/stage-5/Mesh-Finder-T096-zephyr-stage5.uf2` via the T096 bootloader drive. Unplug USB and power the T096 from battery. In Bluefruit Connect, connect to **Mesh-Finder T096** and open **UART** in ASCII mode. Enter the PIN shown on the T096 if prompted. Verify the Stage 5 status line includes `controls=menu`. [Bluefruit UART instructions](https://learn.adafruit.com/bluefruit-le-connect/uart-terminal)
2. Use a known, discoverable repeater with the matching radio profile within direct range. Hold **USER** for two seconds and release it to open **Actions**. A short press moves through **Discover**, **Ping repeater**, **Sleep**, and **Back**. A long press and release selects the displayed action. Select **Discover** and look in Bluefruit for `discover_start via=button`, `discover_tx` with `tx=0 rx=0`, `discover_reply`, and `discover_done`. Each reply reports local RSSI and SNR and the peer's SNR in quarter-dB units. Nodes first heard through active discovery display a short key until a signed advert provides a name. The Bluetooth `discover` command is also available.
3. Send `nodes` from Bluefruit. Insert a newline with **Return** in the text field before tapping **Send**. Once at least 60 seconds have elapsed after discover transmitted, test the full 64-character key first by sending `ping <key>` with a line ending. You can also use a unique eight-character key prefix or the exact advertised name. A successful selection logs `ping_target` with the full resolved key. A transmitted request logs `ping_tx`, and a matched response logs `ping_reply`. Capture a timeout or validation error if either occurs.
4. After the cooldown, select **Ping repeater** in **Actions**. Short-press to cycle through known repeaters and **Back**. Long-press and release to ping the repeater shown on screen. Check for `ping_target ... via=button`, `ping_tx`, and the matching `ping_reply`. Check the screen feedback. If you send a second request within 60 seconds, expect `request blocked=cooldown`.
5. Select **Sleep** in **Actions** with a long press and release. The display should go dark and BLE should disconnect. Tap **USER** to wake the T096, reconnect in Bluefruit, and check the Stage 5 status line. Wake starts a fresh boot with an empty in-memory node list. The Bluetooth `sleep` command remains available.
6. Copy the UART log before sleeping and again after reconnecting. Paste the output and screen observations into the local field log.

## Protocol and radio behavior

- The firmware boots listening. Explicit requests from authenticated Bluetooth UART or the on-screen menu use the same radio and cooldown. Discovery queries repeaters and sensors with a standard zero-hop control request, a fresh tag, and a full-key reply preference. The app accepts matching zero-hop replies during the request window and merges them by full key. The replies carry an unsigned identity claim. Only a signed advert can supply a node name, and unsigned replies preserve existing signed metadata.
- A targeted ping is MeshCore's anonymous repeater clock/status request (subtype `0x03`). It uses an ephemeral identity and a zero-hop return path. Mesh-Finder checks the reply type, direct empty path, key-derived message authentication, and echoed tag. The RTT includes repeater processing and airtime. The clock reply does not contain remote SNR. [Pinned MeshCore payloads](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/payloads.md#repeater---clock-and-status-request) · [Pinned ZephCore repeater](https://github.com/liquidraver/ZephCore/blob/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore/app/RepeaterMesh.cpp)
- The radio uses the existing 869.618 MHz, 62.5 kHz, SF8, CR 4/5, private sync word profile. The SX1262 setting is −9 dBm before the board's FEM. The app permits one request per minute, skips transmission just after receiving a frame, and caps estimated airtime at one second per request. It resumes passive reception after each request and schedules no automatic retransmissions. The native SX126x backend in this SDK does not implement CAD. Check that this transmit profile is permitted at the test location. [Heltec FEM mode table](https://github.com/HelTecAutomation/HeltecWiKi/blob/main/news/lna/lna.md) · [Ofcom SRD requirements](https://www.ofcom.org.uk/spectrum/radio-equipment/short-range-devices?language=en)
- System OFF stops reception, holds the SX1262 in reset, switches off the GNSS, panel, and FEM rails, and arms the USER GPIO's level sense. Wake restarts the survey. Idle current and wake behavior need a hardware check. [Pinned ZephCore sleep implementation](https://github.com/liquidraver/ZephCore/blob/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore/adapters/board/zephyr_poweroff.c) · [Zephyr Nordic System OFF sample](https://github.com/zephyrproject-rtos/zephyr/tree/main/samples/boards/nordic/system_off)

The Stage 4T GNSS regression remains deferred. Stage 5T can exercise discovery, ping, and sleep without a position fix. [Deferred GNSS work](../agent/TODO.md#deferred-gnss-regression)

## Stage 5T results

| Check | Result | Hardware evidence |
| --- | --- | --- |
| Active discovery | Pass | A 263 ms request produced three recognised zero-hop replies from a repeater (role 2). The node table kept one entry and reported `discover_done replies=3`. Passive reception resumed and the signed advert was recognised. |
| Targeted ping | Fail | The node-name attempt and the reported full-key attempt were rejected. The capture contains `ping error=use-full-key-of-known-role-2-node` and shows no ping transmission. |
| Sleep and wake | Pass via BLE | The operator confirmed that the Bluetooth `sleep` command works and USER wakes the T096. Long-press entry and post-wake BLE reconnect were not separately recorded. |

The recorded public key is valid 64-character hexadecimal text. The error appears before the transmit path and covers several validation failures. The capture does not show the exact command bytes received by the firmware, so the failing validation remains unresolved.

The retest firmware accepts spaces and tabs around the command and target, and assembles command lines across BLE writes up to 95 bytes. It reports separate errors for malformed keys, unknown nodes, ambiguous matches, and incompatible roles. The menu retains the selected repeater's full key as new adverts reorder the Nodes list. These changes and their Bluetooth behavior await hardware retest.

The three recognised replies reported RSSI of −7, −64, and −8 dBm and SNR of +13, +9, and +13 dB. The RSSI spread was up to 57 dB. Zero-hop classification alone cannot establish that the same radio physically transmitted all three frames. The attribution follow-up is tracked for localisation. GNSS tagging remains unverified and the GNSS investigation remains deferred. [Follow-up checklist](../agent/TODO.md)

## Build and verification

Build for `heltec_t096` with the pinned nRF Connect SDK v3.4.3 workspace. Use the existing [standalone build instructions](stage-2-zephyr.md#build) with a fresh build directory. The host checks exercised the discovery wire format, reply filtering, signed metadata preservation, and encrypted clock-request interoperability with upstream MeshCore's Ed25519 key exchange and OpenSSL's AES/HMAC through a host PSA shim. See the [Stage 5T results](#stage-5t-results) for hardware status.

The original Stage 5 build used 229,448 bytes of flash and 75,036 bytes of RAM. Its UF2 SHA-256 was `80989f249d0e1ddce65b8e8119d1336c29034eb883bb2a3124e7f5d207419f83`.

The retest build used 231,332 bytes of flash and 76,036 bytes of RAM. Its 462,848-byte UF2 matches the application HEX and writes to `0x26000–0x5e7ff`. SHA-256 is `1d6b3d9a8909015bd97977a40a2c6fbc68a49fb61e586b50a67c53835b35cbc4`. Host checks accepted the full key from the hardware capture across command splits and surrounding whitespace, exercised name and prefix collisions, and verified menu selection remained tied to the same full key after the node table reordered.
