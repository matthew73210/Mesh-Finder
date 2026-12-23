# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. |
| Current stage | Stage 3T GNSS and RF passed. Visual screen confirmation is pending. |
| Build status | Stage 3 T096 UF2 built with nRF Connect SDK v3.4.3 and checked against the application HEX. See the [build record](../docs/stage-3-zephyr.md#build-and-verification). |
| Test status | Stage 3T hardware logs show fix acquisition, loss and recovery, eight newly tagged packets with fresh fixes, and two RF-only packets during fix loss. Display operations reported success. See the [Stage 3T result](../docs/stage-3-zephyr.md#stage-3t-result). |
| Known issues | Visible ST7735S output is unrecorded in the capture. Packet attribution and calibrated RF measurements remain future work. |
| Last validated commit | Stage 3 Zephyr acquisition and status screen commit. Run `git log -1 --format=%H -- agent/PROJECT_STATE.md` to resolve its SHA-256 ID. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Review the visible screen observations once supplied in the local field log. |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
