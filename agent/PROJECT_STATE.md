# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0–5, including hardware retests. Stage 6, including the native GNSS retest and persistent history, accepted with field follow-ups. |
| Current stage | Stage 7 localisation firmware at `v0.7.1`. Stage 7T field test found screen and GNSS issues; retest is pending. |
| Build status | Stage 7 T096 UF2 estimates position, horizontal range and bearing from GPS-tagged tracker replies. Build `v0.7.1` adds on-screen tracker ping events and a collecting sample count. Host checks pass. UF2 is `build/stage-7/Mesh-Finder-T096-zephyr-stage7-v0.7.1.uf2`; it is not yet hardware tested. [Build](../docs/stage-7-localisation.md#verification) |
| Test status | Operator observed a live GNSS fix after about 45 seconds and correct COG while moving. The USB snapshot, taken before the fix, exported 108 retained records from nine boots with all 25 historical fix IDs matched. [Closeout](../docs/stage-6-history.md#stage-6-closeout) |
| Known issues | Stage 7T field test: GNSS fix took about 300 s with listed satellites showing blank C/N0 and lost fix repeatedly. The receiver reports no fix and blank C/N0 itself; the firmware path matches the references. Evidence points to antenna placement or the RF path. COG did not show when fix was missing. Tracker ping was reported as 60 s, but the saved log shows 20 s gaps. No estimate appeared; many tagged replies exceeded HDOP 4 and the logged route had poor geometry. One reported lockup after roughly 20 minutes idle remains unexplained. Host tests found that the tracker fit can accept a wrong `solved` position near a walked-area corner, and that points on one circle have a second exact solution. The default −9 dBm TX setting is unmeasured. |
| Last validated firmware | Stage 6.3, native GNSS and USB history verified on T096 with the scope above. |
| Next action | Flash the Stage 7 `v0.7.1` UF2, retest tracker screen events and cadence, and send `data` while tracking is active with a fresh fix and a two-sided route. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
