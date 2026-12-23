# Development checklist

0. [x] Repository and agent initialisation.
1. [x] Upstream MeshCore, mandatory ZephCore assessment, and T096 hardware analysis. [Pinned assessment](ARCHITECTURE.md#zephcore-evaluation)
2. [x] Zephyr/NCS firmware foundation, compilation, and T096 UF2 validation.
   - [x] **Stage 2T — T096 hardware test and console analysis.** Verified UF2 boot, console, receiver startup, and LoRa PHY reception. [Hardware test result](../docs/stage-2-testing.md#result--pass)
3. [ ] GNSS and RF measurement acquisition on the Zephyr/NCS foundation.
4. [ ] Passive node discovery.
5. [ ] Active discovery and pinging.
6. [ ] Persistent measurement storage.
7. [ ] Mathematical localisation algorithm.
8. [ ] On-device user interface.
9. [ ] Hardware validation and field testing.

Stage 2T passed. Stage 3 awaits user approval. The earlier prototype results are recorded in [PROJECT_STATE.md](PROJECT_STATE.md).
