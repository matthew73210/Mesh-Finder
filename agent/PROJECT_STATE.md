# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 5 is closed by the operator. Stage 6 software is complete and Stage 6T hardware testing is pending. |
| Build status | The Stage 6 UF2 includes the color repeater picker, single-target tracking, GPS and packet pages, and history export over Bluetooth and USB. It was built with pinned nRF Connect SDK v3.4.3 and checked against the application HEX. [Build record](../docs/stage-6-history.md#build-and-verification) |
| Test status | The operator confirmed the Stage 5 page rotation and hold prompt work. Earlier button discovery, targeted ping, deduplication, and cooldown checks passed. Stage 6 history passed simulated NOR checks. [Stage 5T results](../docs/stage-5-active.md#stage-5t-results) · [Stage 6 test](../docs/stage-6-history.md#stage-6t-test) |
| Known issues | GNSS reported no fix and zero satellites in Stage 4T. GNSS investigation is deferred. The reported indoor RSSI variation is closed as a Stage 5 issue. [Follow-up checklist](TODO.md#deferred-gnss-regression) |
| Last validated firmware commit | Stage 6 repeater tracker build. Run `git log -1 --format=%H -- firmware/src/main.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Verify the color picker, tracker and GPS pages, and compare the history over USB and after restart on the physical T096. Keep GNSS investigation deferred. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
