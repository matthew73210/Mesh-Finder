# Mesh-Finder

Mesh-Finder is a planned standalone firmware application for the **Heltec Mesh Node T096**. Its goal is to help an operator locate MeshCore radio transmitters in the field without an internet connection.

Planned capabilities include passive packet reception, active discovery and targeted pings where supported, and identifying the physical transmitter when packet evidence allows. The operator will collect and store repeated GNSS-tagged RSSI and SNR measurements while moving. The device will use those observations to estimate node position and uncertainty, with results available through its display and controls.

## Development status

Mesh-Finder's Zephyr/NCS firmware builds a drag-and-drop UF2 for the Heltec T096. Stage 6 is closed. Stage 7 estimates repeater position, horizontal range and bearing from GPS-tagged tracker replies. Stage 7T field validation against a known repeater is pending. [Stage 7 model](docs/stage-7-localisation.md) · [Project state](agent/PROJECT_STATE.md)

## Contributing

Start with the [repository instructions](AGENTS.md) and [project handoff](agent/README.md).

## Build

Use the pinned NCS workspace to reproduce the standalone UF2. [Stage 6 build record](docs/stage-6-history.md#build-and-verification)

Bluetooth is off by default because it is suspected to affect GNSS acquisition on the T096. The no-Bluetooth `v0.7.2` test UF2 is at [build/gnss-no-ble/Mesh-Finder-T096-zephyr-v0.7.2-gnss-no-ble.uf2](build/gnss-no-ble/Mesh-Finder-T096-zephyr-v0.7.2-gnss-no-ble.uf2). To make a diagnostic build with Bluetooth, set `CONFIG_MESH_FINDER_BLE=y` in the build configuration; the build log and startup will show the GNSS warning. [No-Bluetooth build record](docs/stage-6.3-gnss.md#no-bluetooth-gnss-test-build-v072)

## Attribution and licence

Mesh-Finder builds on the work of the MeshCore project. Stage 0 took its MIT licence verbatim from MeshCore's `main` branch at commit `0ec908371c9e3e6c9244edff323990cfcf794a88`, including the copyright notice for Scott Powell / rippleradios.com. [MeshCore upstream](https://github.com/meshcore-dev/MeshCore)

See [LICENSE](LICENSE) for the MIT terms and [REFERENCES.md](agent/REFERENCES.md) for the upstream snapshot and third-party licence considerations.

## Field testing

Append each test request, firmware version, observations and console output to `results.md` at the repository root. Create it if needed. Git ignores this file. Stage documents contain redacted findings.
