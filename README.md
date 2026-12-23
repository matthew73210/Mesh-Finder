# Mesh-Finder

Mesh-Finder is a planned standalone firmware application for the **Heltec Mesh Node T096**. Its goal is to help an operator locate MeshCore radio transmitters in the field without an internet connection.

Planned capabilities include passive packet reception, active discovery and targeted pings where supported, and identifying the physical transmitter when packet evidence allows. The operator will collect and store repeated GNSS-tagged RSSI and SNR measurements while moving. The device will use those observations to estimate node position and uncertainty, with results available through its display and controls.

## Development status

Mesh-Finder's Zephyr/NCS firmware builds a drag-and-drop UF2 for the Heltec T096. Stage 5 adds on-demand MeshCore discovery, targeted repeater ping from iPhone Bluetooth UART, and sleep with USER-button wake. Stage 5T hardware testing is pending. [Stage 5 test instructions](docs/stage-5-active.md#test-on-the-iphone) · [Project state](agent/PROJECT_STATE.md)

## Build

Use the pinned NCS workspace to reproduce the standalone UF2. [Stage 5 build record](docs/stage-5-active.md#build-and-verification)

## Attribution and licence

Mesh-Finder builds on the work of the MeshCore project. Stage 0 took its MIT licence verbatim from MeshCore's `main` branch at commit `0ec908371c9e3e6c9244edff323990cfcf794a88`, including the copyright notice for Scott Powell / rippleradios.com. [MeshCore upstream](https://github.com/meshcore-dev/MeshCore)

See [LICENSE](LICENSE) for the MIT terms and [REFERENCES.md](agent/REFERENCES.md) for the upstream snapshot and third-party licence considerations.
