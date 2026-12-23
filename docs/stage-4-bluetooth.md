# Stage 4 · iPhone Bluetooth serial

## Connect in the field

1. Flash `Mesh-Finder-T096-zephyr-stage4-ble.uf2` via the T096 bootloader drive. After flashing, unplug USB and power the T096 from its battery.
2. On the iPhone, open **Bluefruit Connect**, allow Bluetooth access, and tap **Connect** next to **Mesh-Finder T096**. Choose **UART** and use ASCII view. Any iOS serial app that supports the Nordic UART Service can use the same stream. [Bluefruit Connect on the App Store](https://apps.apple.com/us/app/bluefruit-connect/id830125974) · [Adafruit UART guide](https://learn.adafruit.com/bluefruit-le-connect/uart-terminal)
3. If prompted to pair, enter the six-digit **BT PIN** from the T096 screen. **BT** appears in the screen header when an authenticated listener is subscribed. Status lines arrive every five seconds, and packet and advert lines arrive as the radio hears traffic.
4. Keep the terminal open during the test. In Bluefruit Connect, tap **Copy** before leaving the UART view and paste the text into the local field log. The stream is live. Samples taken while disconnected are unavailable through the Bluetooth terminal. The T096 keeps listening and updating its Nodes screen.
5. Disconnect in the app, reconnect, and confirm the status lines resume. Enter a new PIN if iOS prompts again. The firmware does not store Bluetooth bonds.

If the UART view shows no status, check for the PIN prompt and the **BT** indicator. [nRF Connect for Mobile](https://apps.apple.com/us/app/nrf-connect-for-mobile/id1054362403) can also subscribe to notifications on the Nordic UART TX characteristic (`6e400003-b5a3-f393-e0a9-e50e24dcca9e`).

## Firmware behavior

The firmware sends the same survey lines over USB and Bluetooth LE. It uses Nordic's UART Service, an authenticated BLE connection, and a bounded queue so a slow phone cannot block the survey loop. The status field `ble_drops` counts Bluetooth output lost when the queue fills, a subscription ends, or sending fails. Writes from the phone do not run commands. The Bluetooth link is local to the phone and T096. LoRa remains receive-only.

The MeshCore app uses a binary companion-radio protocol over BLE, including a device query and app-start handshake. Its messages and companion CLI require that protocol. This build implements the plain-text UART option for live survey output. [Pinned MeshCore companion protocol](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/companion_protocol.md) · [Pinned companion CLI](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/companion_cli.md)

The pinned ZephCore companion and T096 target were consulted for the board and authenticated subscription behavior. Mesh-Finder uses the stock NCS NUS service with authenticated characteristic permissions and the Zephyr nRF52840 controller. The app-only UF2 retains the existing bootloader layout. [ZephCore BLE reference](https://github.com/liquidraver/ZephCore/tree/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore) · [Nordic UART sample documentation](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/peripheral_uart/README.html)

## Build verification

The pinned nRF Connect SDK v3.4.3 build used 216,964 bytes of flash and 69,100 bytes of RAM. The 434,176-byte UF2 matches the application HEX and writes to `0x26000–0x5afff`. Its SHA-256 is `13a49a311959a4ba5889e6725b53131d55481c6a014ffe6b4c78bf23a800bbc0`. The build enables one authenticated BLE connection and retains USB serial, GNSS, the display, and the native SX126x receiver. Zephyr marks its software BLE controller experimental. iPhone pairing, uninterrupted field capture, and reconnection still need hardware verification.
