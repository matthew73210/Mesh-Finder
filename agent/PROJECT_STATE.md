# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.2 investigates GNSS fix acquisition on the T096. Stage 6T remains partially validated, with its remaining field checks tracked separately. |
| Build status | The Stage 6.2 field UF2 applies ZephCore’s nRF52840 DC/DC settings and a 20-second tracker cadence. It was built with pinned nRF Connect SDK v3.4.3 and checked against the application HEX. [DC/DC comparison build](../docs/stage-6-gnss.md#zephcore-dcdc-comparison-build) |
| Test status | Stage 6T confirmed the status, GPS, satellite, packet and Actions displays, radio reception, storage initialization, and history readback across two boot IDs with zero console drops. A paired sleep/reboot capture and GPS-tagged records remain open. [Stage 6T results](../docs/stage-6-history.md#stage-6t-results) |
| Known issues | The Stage 6.2 reference startup succeeded and GNSS updates advanced, but after about 5½ minutes the receiver still reported no fix, with 11 visible satellites and zero used in the GPS snapshot. Two entries in the captured satellite page reported 14 and 16 dB-Hz. The root cause remains open. The reported RSSI variation is closed. [Stage 6.2 result](../docs/stage-6-gnss.md#reference-startup-hardware-result) |
| Last validated firmware commit | Stage 6.2 DC/DC comparison build. Run `git log -1 --format=%H -- firmware/src/main.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Compare the DC/DC field build with the earlier reference startup capture under matched conditions. Stage 6T still needs the navigation, tracker, voltage and history retests. [Stage 6.2 procedure](../docs/stage-6-gnss.md#zephcore-dcdc-comparison-build) · the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
