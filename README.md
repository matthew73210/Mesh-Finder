# Mesh-Finder

Mesh-Finder is a planned standalone firmware application for the **Heltec Mesh Node T096**. Its goal is to help an operator locate MeshCore radio transmitters in the field without an internet connection.

Planned capabilities include passive packet reception, active discovery and targeted pings where supported, and identifying the physical transmitter when packet evidence allows. The operator will collect and store repeated GNSS-tagged RSSI and SNR measurements while moving. The device will use those observations to estimate node position and uncertainty, with results available through its display and controls.

## Development status

Mesh-Finder's selected firmware architecture is Zephyr with nRF Connect SDK, with UF2 builds for the Heltec T096. Stage 1 has verified the existing ZephCore T096 target and assessed components for reuse. The Zephyr/NCS foundation awaits approval. See the [project state](agent/PROJECT_STATE.md) and [development checklist](agent/TODO.md).

## Earlier prototype build

From the repository root with PlatformIO Core 6 installed:

```sh
pio run -e mesh_finder_t096
```

This command builds the earlier PlatformIO/Arduino prototype. See the [prototype build record](docs/stage-2-build.md) and [acquisition notes](docs/stage-3-acquisition.md) for its measured results and hardware validation status.

## Attribution and licence

Mesh-Finder builds on the work of the MeshCore project. Stage 0 took its MIT licence verbatim from MeshCore's `main` branch at commit `0ec908371c9e3e6c9244edff323990cfcf794a88`, including the copyright notice for Scott Powell / rippleradios.com. [MeshCore upstream](https://github.com/meshcore-dev/MeshCore)

See [LICENSE](LICENSE) for the MIT terms and [REFERENCES.md](agent/REFERENCES.md) for the upstream snapshot and third-party licence considerations.
