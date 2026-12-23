# Mesh-Finder

Mesh-Finder is a planned standalone firmware application for the **Heltec Mesh Node T096**. Its goal is to help an operator locate MeshCore radio transmitters in the field without an internet connection.

Planned capabilities include passive packet reception, active discovery and targeted pings where supported, and identifying the physical transmitter when packet evidence allows. The operator will collect and store repeated GNSS-tagged RSSI and SNR measurements while moving. The device will use those observations to estimate node position and uncertainty, with results available through its display and controls.

## Development status

Mesh-Finder's Stage 2 Zephyr/NCS firmware is receive-only and builds a drag-and-drop UF2 for the Heltec T096. The [Stage 2T hardware test](docs/stage-2-testing.md#result--pass) passed on the physical unit. Stage 3 GNSS and RF measurement acquisition awaits approval. See the [project state](agent/PROJECT_STATE.md) and [development checklist](agent/TODO.md).

## Build

Use the [Zephyr build record](docs/stage-2-zephyr.md) to reproduce the standalone UF2 with the pinned NCS workspace. The [prototype build record](docs/stage-2-build.md) covers the earlier PlatformIO/Arduino implementation.

## Attribution and licence

Mesh-Finder builds on the work of the MeshCore project. Stage 0 took its MIT licence verbatim from MeshCore's `main` branch at commit `0ec908371c9e3e6c9244edff323990cfcf794a88`, including the copyright notice for Scott Powell / rippleradios.com. [MeshCore upstream](https://github.com/meshcore-dev/MeshCore)

See [LICENSE](LICENSE) for the MIT terms and [REFERENCES.md](agent/REFERENCES.md) for the upstream snapshot and third-party licence considerations.
