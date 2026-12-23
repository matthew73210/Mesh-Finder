# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. |
| Current stage | Stage 3T awaits physical console and screen observations. |
| Build status | Stage 3 T096 UF2 built with nRF Connect SDK v3.4.3 and checked against the application HEX. See the [build record](../docs/stage-3-zephyr.md#build-and-verification). |
| Test status | Stage 2T verified physical LoRa reception. Stage 3 passed sanitized host tests for packet association and GNSS fix eligibility. Physical Stage 3 testing is pending. |
| Known issues | Verify the UC6580 fix and the ST7735S status screen on the device. Packet attribution and calibrated RF measurements remain future work. |
| Last validated commit | Stage 3 Zephyr acquisition and status screen commit. Run `git log -1 --format=%H -- agent/PROJECT_STATE.md` to resolve its SHA-256 ID. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Flash the Stage 3 UF2 and review the local field log against the [hardware test instructions](../docs/stage-3-zephyr.md#hardware-test). |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
