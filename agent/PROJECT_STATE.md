# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. |
| Current stage | Stage 4 software includes an iPhone Bluetooth serial console. Stage 4T hardware testing is pending. |
| Build status | Stage 4 T096 Bluetooth UF2 built with nRF Connect SDK v3.4.3 and checked against the application HEX and partition boundaries. [Build record](../docs/stage-4-bluetooth.md#build-verification) |
| Test status | Stage 4 passed host discovery checks. Stage 3T passed GNSS, RF, and basic display hardware checks. Stage 4 Bluetooth pairing and capture await hardware validation. [Stage 4 verification](../docs/stage-4-discovery.md#build-and-verification) · [Stage 3T result](../docs/stage-3-zephyr.md#stage-3t-result) |
| Known issues | The operator reported slow GNSS acquisition and quick fix loss. Packet attribution and calibrated RF measurements remain future work. |
| Last validated commit | Stage 4 Bluetooth console commit. Run `git log -1 --format=%H -- agent/PROJECT_STATE.md` to resolve its SHA-256 ID. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Run Stage 4T on the T096 and review the console and screen observations before proceeding to Stage 5. [Test instructions](../docs/stage-4-discovery.md#hardware-test) |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
