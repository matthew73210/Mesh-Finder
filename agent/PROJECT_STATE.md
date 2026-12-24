# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. Stage 5, active discovery, targeted ping, and action pages. Stage 6 software, GPS detail pages and persistent measurement history. |
| Current stage | Stage 6.3 tests repeatable GNSS acquisition and the UC6580 constellation configuration. Stage 6T field checks remain partially validated. |
| Build status | Standard T096 UF2 adds Sat signals, a shorter page loop, partial TFT updates, read-only acquisition and rate selection after a sustained fix. [Build](../docs/stage-6.3-gnss.md#build-and-verification) |
| Test status | The earlier standard build fixed in 150.670 seconds and tagged 14 packets. The action-page retest exported 108 records. Its 43-second GNSS snapshot reported 1 Hz valid NMEA, zero fix, and no measured signals. [Retest analysis](../docs/stage-6.3-gnss.md#latest-no-fix-capture-and-acquisition-changes) |
| Known issues | Weak receiver signal acquisition and repeatable fix retention remain open. The user reports quick ZephCore fixes. The initial GNSS rate request was not verified on this module. |
| Last validated firmware | Stage 6.3 signal page and read-only acquisition policy compiled and passed host checks. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Run the standard build on battery, then capture one `data` export at first live fix or after ten minutes. the local field log |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
