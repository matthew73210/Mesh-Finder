# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.3 tests repeatable GNSS acquisition and the UC6580 constellation configuration. Stage 6T field checks remain partially validated. |
| Build status | Standard T096 UF2 includes separate action pages, a hold countdown, COG, GNSS rate diagnostics, and a provisional tracker map with the 20-second ping interval. [Stage 6.3 build](../docs/stage-6.3-gnss.md#build-and-verification) |
| Test status | Stage 6.3 acquired its first fix in 150.670 seconds and tagged 14 new packets. The export matched all 25 fix rows across 102 records. GNSS returned to no-fix by export time. [Field evidence](../docs/stage-6.3-gnss.md#stage-63-field-result) |
| Known issues | Sustained GNSS acquisition, receiver readback and the new UI, rate and tracker estimate await physical validation. NavIC depends on the installed receiver firmware. |
| Last validated firmware | Stage 6.3 action pages, GNSS rate and tracker map compiled and passed host checks. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Flash the updated field image and capture one `data` export during a walk with tracking active. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
