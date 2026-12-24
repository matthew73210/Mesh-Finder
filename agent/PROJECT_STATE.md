# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.2 investigates GNSS fix acquisition on the T096. Stage 6T remains partially validated, with its remaining field checks tracked separately. |
| Build status | The Stage 6 UF2 includes the color repeater picker, 10-second single-target tracking, circular main pages, a measured battery-voltage header, GPS and packet pages, and history export over Bluetooth and USB. It was built with pinned nRF Connect SDK v3.4.3 and checked against the application HEX. [Build record](../docs/stage-6-history.md#build-and-verification) |
| Test status | Stage 6T confirmed the status, GPS, satellite, packet and Actions displays, radio reception, storage initialization, and history readback across two boot IDs with zero console drops. A paired sleep/reboot capture and GPS-tagged records remain open. [Stage 6T results](../docs/stage-6-history.md#stage-6t-results) |
| Known issues | Stage 6T saw zero satellites used despite 10–16 visible outdoors. Stage 6.2 records the receiver's backup supply, satellite selection, and candidate causes. The root cause awaits controlled hardware tests. The reported RSSI variation is closed. [Stage 6.2 investigation](../docs/stage-6-gnss.md) |
| Last validated firmware commit | Stage 6 corrective build. Run `git log -1 --format=%H -- firmware/src/main.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Run matched cold-start and immediate-restart GNSS captures with Mesh-Finder and a working reference. Stage 6T still needs the navigation, tracker, voltage and history retests. [Stage 6.2 test plan](../docs/stage-6-gnss.md#controlled-hardware-comparisons-required) · the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
