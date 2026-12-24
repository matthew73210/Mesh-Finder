# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.2 investigates GNSS fix acquisition on the T096. Stage 6T remains partially validated, with its remaining field checks tracked separately. |
| Build status | The Stage 6.2 field UF2 adds a single `data` export over USB and Bluetooth and quiets routine packet and status output. It includes the ZephCore DC/DC settings and 20-second tracker cadence. [Build record](../docs/stage-6-gnss.md#dcdc-hardware-result-and-consolidated-export) |
| Test status | Stage 6.2 confirmed GNSS acquisition at 129.018 seconds, reported 11 GPS-tagged packets, and stored 61 records with zero errors and zero console drops. The captured history page contains older RF-only records. The tracker capture shows one transmit and a timeout. [Hardware result](../docs/stage-6-gnss.md#dcdc-hardware-result-and-consolidated-export) |
| Known issues | Fix was intermittent as orientation changed. GNSS retention and whether DC/DC caused the improvement remain open. The reported RSSI variation is closed. |
| Last validated firmware commit | Stage 6.2 consolidated export build. Run `git log -1 --format=%H -- firmware/src/main.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Run `data` on the T096 and verify the full export and GPS fix rows by record ID. Capture consecutive tracker transmissions and compare fix retention under controlled conditions. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
