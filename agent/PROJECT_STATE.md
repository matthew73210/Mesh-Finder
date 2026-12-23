# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. |
| Current stage | Stage 5T remains open for field UI, BLE text ping, and sleep/wake retesting. |
| Build status | The Stage 5 UF2 puts Discover, Ping, and Sleep in the regular page rotation and shows hold-to-release progress. The configurable timeout and radio cooldown remain available. The pinned nRF Connect SDK v3.4.3 build was checked against the application HEX. [Build record](../docs/stage-5-active.md#build-and-verification) |
| Test status | Button-triggered discovery, node deduplication, targeted ping, and cooldown passed. The retest recorded four replies from one node, 468 ms ping airtime, 4,637 ms RTT, an independent receiver trace, and zero console drops. [Stage 5T results](../docs/stage-5-active.md#stage-5t-results) |
| Known issues | Repeated RF measurements differ by approximately 50–60 dB. Investigate transmitter attribution before localisation development. GNSS reported no fix and zero satellites in Stage 4T. GNSS investigation is deferred. [Follow-up checklist](TODO.md) |
| Last validated firmware commit | Stage 5 action-page build. Run `git log -1 --format=%H -- firmware/src/main.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Flash the updated UF2 and verify the page rotation and two-second hold prompt, then retest BLE text ping and sleep/wake. Keep GNSS investigation deferred. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
