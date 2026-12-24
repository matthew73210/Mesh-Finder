# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.3 tests repeatable GNSS acquisition and the UC6580 constellation configuration. Stage 6T field checks remain partially validated. |
| Build status | Standard T096 UF2 uses the official Zephyr generic NMEA driver for fixes and satellite observations. [Build](../docs/stage-6.3-gnss.md#current-build--native-zephyr-gnss) |
| Test status | The earlier standard build fixed in 150.670 seconds and tagged 14 packets. The action-page retest exported 108 records. Its 43-second GNSS snapshot reported 1 Hz valid NMEA, zero fix, and no measured signals. [Retest analysis](../docs/stage-6.3-gnss.md#latest-no-fix-capture-and-acquisition-changes) |
| Known issues | Weak receiver signal acquisition and repeatable fix retention remain open. The user reports quick ZephCore fixes. The restored driver uses the receiver’s existing update rate. |
| Last validated firmware | The Stage 6.3 standard image with the native Zephyr acquisition path compiled and passed host checks. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Run the standard build on battery, then capture one `data` export at first live fix or after ten minutes. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
