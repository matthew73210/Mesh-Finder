# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 hardware test and console analysis. |
| Current stage | Stage 2T passed. Stage 3 awaits user approval. |
| Build status | Standalone T096 UF2 built with nRF Connect SDK v3.4.3. See the [Zephyr build record](../docs/stage-2-zephyr.md). |
| Test status | The T096 booted the UF2 and reported a ready receiver with three accepted LoRa frames in the [Stage 2T capture](../docs/stage-2-testing.md#result--pass). |
| Known issues | The hardware capture leaves the board revision and bootloader ID unrecorded. GNSS, packet attribution, and RF metric calibration remain unverified. |
| Last validated commit | Stage 2T result commit. Run `git log -1 --format=%H -- agent/PROJECT_STATE.md` to resolve its SHA-256 ID. |
| Validated Git baseline | Stage 2 Zephyr foundation `previous project revision`. |
| Next action | After approval, implement GNSS and RF measurement acquisition on the Zephyr/NCS foundation. |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
