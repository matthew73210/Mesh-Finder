# Development checklist

0. [x] Repository and agent initialisation.
1. [x] Upstream MeshCore, mandatory ZephCore assessment, and T096 hardware analysis. [Pinned assessment](ARCHITECTURE.md#zephcore-evaluation)
2. [x] Zephyr/NCS firmware foundation, compilation, and T096 UF2 validation.
   - [x] **Stage 2T — T096 hardware test and console analysis.** Verified UF2 boot, console, receiver startup, and LoRa PHY reception. [Hardware test result](../docs/stage-2-testing.md#result--pass)
3. [x] GNSS and RF measurement acquisition on the Zephyr/NCS foundation, with a status screen.
   - [ ] **Stage 3T — GNSS, RF and screen hardware test.** Capture the physical board's the local field log and review them against the [test instructions](../docs/stage-3-zephyr.md#hardware-test).
4. [ ] Passive node discovery.
5. [ ] Active discovery and pinging.
6. [ ] Persistent measurement storage.
7. [ ] Mathematical localisation algorithm.
8. [ ] On-device user interface.
9. [ ] Hardware validation and field testing.

Stage 3T GNSS and RF passed. Visual screen confirmation is pending. [Hardware test result](../docs/stage-3-zephyr.md#stage-3t-result)
