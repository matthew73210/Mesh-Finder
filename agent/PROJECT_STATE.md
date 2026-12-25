# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0–5, including hardware retests. Stage 6, including the native GNSS retest and persistent history, accepted with field follow-ups. |
| Current stage | Stage 7 localisation firmware built. Stage 7T known-position field test is pending. |
| Build status | Stage 7 T096 UF2 estimates position, horizontal range and bearing from GPS-tagged tracker replies. Freebuff build `previous project revision` (firmware `0.7.0`) adds the firmware version and radio profile lines in startup and `data`. Host checks pass. UF2 is `build/stage-7/Mesh-Finder-T096-zephyr-stage7-freebuff.uf2`; it is not yet hardware tested. [Build](../docs/stage-7-localisation.md#verification) |
| Test status | Operator observed a live GNSS fix after about 45 seconds and correct COG while moving. The USB snapshot, taken before the fix, exported 108 retained records from nine boots with all 25 historical fix IDs matched. [Closeout](../docs/stage-6-history.md#stage-6-closeout) |
| Known issues | One reported lockup after roughly 20 minutes idle remains unexplained. In-range tracker selection and estimate, repeat fix retention, and paired USB/BLE history remain field follow-ups. Host tests found that the tracker fit can accept a wrong `solved` position near a walked-area corner, and that points on one circle have a second exact solution. The default −9 dBm TX setting is unmeasured. |
| Last validated firmware | Stage 6.3, native GNSS and USB history verified on T096 with the scope above. |
| Next action | Flash the Freebuff UF2, then track an in-range repeater of known position and capture one `data` export with the new version and radio profile lines. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
