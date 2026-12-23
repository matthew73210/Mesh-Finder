# Mesh-Finder

Mesh-Finder is a planned standalone firmware application for the **Heltec Mesh Node T096**. Its goal is to help an operator locate MeshCore radio transmitters in the field without an internet connection.

Planned capabilities include passive packet reception, active discovery and targeted pings where supported, and identifying the physical transmitter when packet evidence allows. The operator will collect and store repeated GNSS-tagged RSSI and SNR measurements while moving. The device will use those observations to estimate node position and uncertainty, with results available through its display and controls.

## Development status

Mesh-Finder's receive-only Zephyr/NCS firmware builds a drag-and-drop UF2 for the Heltec T096. Stage 4 adds passive discovery from signed public MeshCore adverts and a Nodes page alongside the GNSS and RF status page. A Bluetooth LE serial console supports iPhone field capture. Stage 4T hardware testing is pending. [iPhone connection](docs/stage-4-bluetooth.md) · [Test instructions](docs/stage-4-discovery.md#hardware-test) · [Project state](agent/PROJECT_STATE.md)

## Build

Use the pinned NCS workspace to reproduce the standalone UF2. [Stage 4 build record](docs/stage-4-discovery.md#build-and-verification)

## Attribution and licence

Mesh-Finder builds on the work of the MeshCore project. Stage 0 took its MIT licence verbatim from MeshCore's `main` branch at commit `0ec908371c9e3e6c9244edff323990cfcf794a88`, including the copyright notice for Scott Powell / rippleradios.com. [MeshCore upstream](https://github.com/meshcore-dev/MeshCore)

See [LICENSE](LICENSE) for the MIT terms and [REFERENCES.md](agent/REFERENCES.md) for the upstream snapshot and third-party licence considerations.
