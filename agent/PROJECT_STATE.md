# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. |
| Current stage | Stage 2T, T096 hardware test and console analysis. |
| Build status | Standalone T096 UF2 built with nRF Connect SDK v3.4.3. See the [Zephyr build record](../docs/stage-2-zephyr.md). |
| Test status | UF2 and resolved firmware configuration verified on the host. Physical T096 boot and reception await a console capture. |
| Known issues | Confirm the physical bootloader, radio link and gain state on hardware. Stage 3 GNSS and RF measurement acquisition still needs implementation on Zephyr/NCS. |
| Last validated commit | Stage 2 Zephyr foundation commit. Run `git log -1 --format=%H -- agent/PROJECT_STATE.md` to resolve its SHA-256 ID. |
| Validated Git baseline | ZephCore assessment commit `previous project revision`. |
| Next action | Follow the [Stage 2T hardware test](../docs/stage-2-testing.md) and review the filled-in the local field log before Stage 3. |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
