# Stage 4 · iPhone Bluetooth serial

## Connect in the field

1. Flash `Mesh-Finder-T096-zephyr-stage4-ble.uf2` via the T096 bootloader drive. After flashing, unplug USB and power the T096 from its battery.
2. On the iPhone, open **Bluefruit Connect**, allow Bluetooth access, and tap **Connect** next to **Mesh-Finder T096**. Choose **UART** and use ASCII view. Any iOS serial app that supports the Nordic UART Service can use the same stream. [Bluefruit Connect on the App Store](https://apps.apple.com/us/app/bluefruit-connect/id830125974) · [Adafruit UART guide](https://learn.adafruit.com/bluefruit-le-connect/uart-terminal)
3. If prompted to pair, enter the six-digit code from the T096's **Bluetooth PIN** screen. After pairing, **BT** appears in the header when an authenticated listener is subscribed. Status lines arrive every five seconds, and packet and advert lines arrive as the radio hears traffic.
4. Keep the terminal open during the test. In Bluefruit Connect, tap **Copy** before leaving the UART view and paste the text into the local field log. The stream is live. Samples taken while disconnected are unavailable through the Bluetooth terminal. The T096 keeps listening and updating its Nodes screen.
5. Disconnect in the app, reconnect, and confirm the status lines resume. Enter a new PIN if iOS prompts again. The firmware does not store Bluetooth bonds.

If the UART view shows no status, check for the PIN prompt and the **BT** indicator. [nRF Connect for Mobile](https://apps.apple.com/us/app/nrf-connect-for-mobile/id1054362403) can also subscribe to notifications on the Nordic UART TX characteristic (`6e400003-b5a3-f393-e0a9-e50e24dcca9e`).

## Missing PIN retest

The first iPhone test passed BLE advertising and connection. Opening Bluefruit UART produced the iPhone's PIN prompt while the T096 displayed no PIN. The operator later confirmed that the PIN appeared while still running the original Bluetooth UF2. In that build, the PIN header only reads from the passkey callback, so the callback and display path worked at least once. Timing relative to the iPhone prompt, authentication, and UART reception remain unverified. The attached T096 reported `screen=0` and `ble=0` during a separate wired console check.

The original firmware registered both `passkey_display` and `cancel` before starting Bluetooth. Zephyr's SMP Secure Connections path generates the PIN with `bt_rand()` and passes it to `passkey_display`. The app put the code into a shared atomic value. Its normal one-second screen update used that value for the first row, and any security change cleared it. A screen rendering error also stopped subsequent refreshes. The USB console in that build recorded neither the callback nor the PIN, leaving the point of failure unresolved. [Zephyr pairing API](https://docs.zephyrproject.org/latest/doxygen/html/structbt__conn__auth__cb.html)

The updated firmware wakes the display loop as soon as the callback publishes a PIN. The pairing page takes priority over both normal pages. Pairing completion, failure, cancellation, or disconnect clears the page. Display writes are retried after transient rendering errors. The diagnostic build uses `pairing-debug.conf` to print the temporary PIN and pairing events on USB only.

1. Flash `Mesh-Finder-T096-zephyr-stage4-pairing-debug.uf2` and leave USB connected for this attempt. Open the serial console at **115200 baud** before connecting from Bluefruit.
2. Connect to **Mesh-Finder T096** and open **UART**. Note whether the T096 shows the dedicated **Bluetooth PIN** page and whether it matches the six-digit `BLE passkey_display pin=` line. The USB line can supply the code if the screen stays blank.
3. Enter the code, then check USB for `BLE security_changed level=4 error=0`, `BLE pairing_complete`, and `BLE uart_notifications enabled=1`. In Bluefruit, wait for a `Mesh-Finder stage=4` status line and note any `packet=` or `advert packet=` lines.
4. Paste the USB `BLE` lines and your phone and screen observations into the local field log. Replace the six digits on the `pin=` line with `[redacted]`. If pairing fails, keep the full sequence through the error or timeout.

The regular `Mesh-Finder-T096-zephyr-stage4-pairing.uf2` contains the same screen and pairing changes with PIN logging disabled. Disconnect and reconnect on battery power after the diagnostic attempt to finish the field test.

## Firmware behavior

The firmware sends the same survey lines over USB and Bluetooth LE. It uses Nordic's UART Service, an authenticated BLE connection, and a bounded queue so a slow phone cannot block the survey loop. The status field `ble_drops` counts Bluetooth output lost when the queue fills, a subscription ends, or sending fails. Writes from the phone do not run commands. The Bluetooth link is local to the phone and T096. LoRa remains receive-only.

The MeshCore app uses a binary companion-radio protocol over BLE, including a device query and app-start handshake. Its messages and companion CLI require that protocol. This build implements the plain-text UART option for live survey output. [Pinned MeshCore companion protocol](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/companion_protocol.md) · [Pinned companion CLI](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/companion_cli.md)

The pinned ZephCore companion and T096 target were consulted for the board and authenticated subscription behavior. Mesh-Finder uses the stock NCS NUS service with authenticated characteristic permissions and the Zephyr nRF52840 controller. The app-only UF2 retains the existing bootloader layout. [ZephCore BLE reference](https://github.com/liquidraver/ZephCore/tree/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore) · [Nordic UART sample documentation](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/peripheral_uart/README.html)

## Build verification

The original Bluetooth build used 216,964 bytes of flash and 69,100 bytes of RAM. The 434,176-byte UF2 matches the application HEX and writes to `0x26000–0x5afff`. Its SHA-256 is `13a49a311959a4ba5889e6725b53131d55481c6a014ffe6b4c78bf23a800bbc0`. The firmware enables one authenticated BLE connection and retains USB serial, GNSS, the display, and the native SX126x receiver. Zephyr marks its software BLE controller experimental.

Both pairing retest UF2s match their application HEX, with all writes inside the T096 application partition. The linked applications contain the passkey callback and screen, and only the diagnostic build contains the USB PIN message. To reproduce the diagnostic build, add `-- -DEXTRA_CONF_FILE=pairing-debug.conf` to the [standalone build command](stage-2-zephyr.md#build) and use a separate build directory.

| Pairing retest UF2 | Bytes | Flash address range | SHA-256 |
| --- | ---: | --- | --- |
| Regular | 434,688 | `0x26000–0x5b0ff` | `6d61e6b199557b7cffed5d0dc3fbca77f4334623d467aeae656b0ec0f27d4b5e` |
| Diagnostic | 493,568 | `0x26000–0x623ff` | `ad77e2a379fd1a94ee7499f267b34af1c276bb1f9ac95d4a640cdc24d4ad740e` |
