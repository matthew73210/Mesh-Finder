# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.3 tests repeatable GNSS acquisition and the UC6580 constellation configuration. Stage 6T field checks remain partially validated. |
| Build status | The Stage 6.3 UF2 adds UC6580 mask readback and configuration, raw receiver diagnostics in the single-command export, corrected per-signal satellite reporting, and full backlight while awake. Zephyr/NCS, the `data` export, and the 20-second tracker carry forward. [Stage 6.3 build](../docs/stage-6.3-gnss.md#build-and-verification) |
| Test status | Stage 6.2 USB `data` returned all 82 records, including 11 matched fix rows from the earlier successful run. The latest walk yielded 19 RF-only records and no reported fix. Stage 6.3 compiled and passed host replay. [Stage 6.2 evidence](../docs/stage-6.3-gnss.md#stage-62-field-evidence) |
| Known issues | Repeatable acquisition and retention await matched hardware tests. The earlier quiet image cut the shared GNSS/display supply and is superseded. The public UC6580 configuration marks NavIC reserved, so verified use depends on installed receiver firmware. [Stage 6.3 review](../docs/stage-6.3-gnss.md) |
| Last validated firmware commit | Stage 6.3 UC6580 build and host replay. Run `git log -1 --format=%H -- firmware/src/uc6580.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Capture one Stage 6.3 `data` export on the standard T096 build at first fix or after ten minutes. Use the raw NMEA and mask readback to compare against working ZephCore. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
