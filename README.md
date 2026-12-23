# Mesh-Finder

Mesh-Finder is a planned standalone firmware application for the **Heltec Mesh Node T096**. Its goal is to help an operator locate MeshCore radio transmitters in the field without an internet connection.

Planned capabilities include passive packet reception, active discovery and targeted pings where supported, and identifying the physical transmitter when packet evidence allows. The operator will collect and store repeated GNSS-tagged RSSI and SNR measurements while moving. The device will use those observations to estimate node position and uncertainty, with results available through its display and controls.

## Development status

Mesh-Finder's receive-only Zephyr/NCS firmware builds a drag-and-drop UF2 for the Heltec T096. Stage 3 adds GNSS-tagged packet measurements and an on-device status screen. The [Stage 3T hardware capture](docs/stage-3-zephyr.md#stage-3t-result) passed GNSS, RF, and basic display checks. Stage 4 awaits approval. See the [project state](agent/PROJECT_STATE.md) and [development checklist](agent/TODO.md).

## Build

Use the [Stage 3 build record](docs/stage-3-zephyr.md#build-and-verification) to reproduce the standalone UF2 with the pinned NCS workspace.

## Attribution and licence

Mesh-Finder builds on the work of the MeshCore project. Stage 0 took its MIT licence verbatim from MeshCore's `main` branch at commit `0ec908371c9e3e6c9244edff323990cfcf794a88`, including the copyright notice for Scott Powell / rippleradios.com. [MeshCore upstream](https://github.com/meshcore-dev/MeshCore)

See [LICENSE](LICENSE) for the MIT terms and [REFERENCES.md](agent/REFERENCES.md) for the upstream snapshot and third-party licence considerations.
