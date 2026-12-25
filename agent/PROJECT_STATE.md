# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0–5, including hardware retests. Stage 6, including the native GNSS retest and persistent history, accepted with field follow-ups. |
| Current stage | Stage 6 closed. Stage 7 mathematical localisation is ready for approval. |
| Build status | Standard T096 UF2 `previous project revision` uses the official Zephyr generic NMEA driver. [Build](../docs/stage-6.3-gnss.md#current-build--native-zephyr-gnss) |
| Test status | Operator observed a live GNSS fix after about 45 seconds and correct COG while moving. The USB snapshot, taken before the fix, exported 108 retained records from nine boots with all 25 historical fix IDs matched. [Closeout](../docs/stage-6-history.md#stage-6-closeout) |
| Known issues | One reported lockup after roughly 20 minutes idle remains unexplained. In-range tracker selection and estimate, repeat fix retention, and paired USB/BLE history remain field follow-ups. |
| Last validated firmware | Stage 6.3, native GNSS and USB history verified on T096 with the scope above. |
| Next action | Stage 7 mathematical localisation after operator approval. Use known-position field data for tracker validation. |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
