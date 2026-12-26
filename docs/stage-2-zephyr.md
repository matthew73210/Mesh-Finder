# Stage 2 · Zephyr/NCS receive-only foundation

The standalone firmware lives in [firmware/](../firmware/). The [west manifest](../west.yml) pins nRF Connect SDK v3.4.3 LTS at `6df3695c42f7e3d0ae1d1a2632b3754c49e934f8`. Nordic's manifest resolves Zephyr 4.4.2 at `d3802faa1ae4b60a4434cd87329bd100164d8a91` and the required module revisions. The build used Zephyr SDK 1.0.1, Arm GCC 14.3.0, west 1.5.0 and Python 3.15.2 on macOS arm64. [Pinned NCS manifest](https://github.com/nrfconnect/sdk-nrf/blob/6df3695c42f7e3d0ae1d1a2632b3754c49e934f8/west.yml)

## Build

Use a west workspace path without spaces. This NCS revision split the application configuration path at whitespace during Kconfig, so the verified build staged the firmware sources in a temporary workspace. With the Zephyr SDK, west, and the NCS Python build requirements installed, run:

```sh
west init -l Mesh-Finder
west update
west build --no-sysbuild -b heltec_t096 -d build/t096 Mesh-Finder/firmware
```

Run the commands from a new workspace directory that contains a checkout named `Mesh-Finder`. The output is `build/t096/zephyr/zephyr.uf2`. This is an application-only image for the T096 S140 v6 layout. It uses the existing bootloader and links at `0x26000`, with application space ending before `0xD0000`.

## Board support and acquisitions

The target reuses the relevant ZephCore pin and flash layout definitions and retains the ZephCore MIT notice in [the board directory](../firmware/boards/heltec/heltec_t096/). Its SPI2, SX1262 control pins, FEM, and flash layout were cross-checked against the [pinned ZephCore T096 target](https://github.com/liquidraver/ZephCore/tree/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore/boards/nrf52840/heltec_t096).

The native NCS Zephyr driver controls antenna enable, DIO2 RF switching and the 1.8 V TCXO. A board GPIO hog holds the external FEM CTX low for its receive LNA path. That is sufficient for this receive-only configuration without the ZephCore FEM extension. GNSS and display remain inactive. The application subscribes to async LoRa RX and records a frame count and last-frame metadata from the driver. Its diagnostics use the native backend's integer RSSI and SNR and report PHY frames accepted by that driver. The application performs no MeshCore attribution or payload logging.

## Validation

The build used 56,888 bytes of the 680 KiB application flash region and 15,928 bytes of RAM. The emitted UF2 contains 223 blocks for family `0xADA52840`. Its blocks write only the range `0x26000–0x33EFF`, and all 56,880 Intel HEX data bytes matched the UF2. The ELF, resolved pin and LoRa settings, and staged source files were checked. The Devicetree compiler emitted duplicate-address warnings for the SDK's nRF52840 CLOCK/POWER and ACL/flash-controller nodes.

The delivered file is `build/stage-2/Mesh-Finder-T096-zephyr-stage2.uf2` in the Mesh-Finder workspace. Its SHA-256 digest is `ddd86676590f1817f0e6fe002b298554226a3b03e25251a9937428be0b2174de`.

The [Stage 2T hardware checkpoint](stage-2-testing.md) collects boot and reception output from the physical T096. Append console output to [local results.md](../results.md) for review.
