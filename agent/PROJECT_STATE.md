# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. |
| Current stage | Stage 5 software is complete. Stage 5T awaits hardware validation. |
| Build status | One Stage 5 T096 UF2 built with pinned nRF Connect SDK v3.4.3 and checked against the application HEX. [Build record](../docs/stage-5-active.md#build-and-verification) |
| Test status | Stage 5 passed host packet-format and interoperability checks. Stage 4T passed passive discovery, the screens, BLE UART, battery operation, and LoRa reception. [Stage 5 verification](../docs/stage-5-active.md#build-and-verification) · [Stage 4T results](../docs/stage-4-discovery.md#stage-4t-results) |
| Known issues | GNSS reported zero satellites and no fix after 10 minutes outdoors under clear skies despite continuous GNSS updates. Stage 3 previously reported up to 12 satellites. Investigation is deferred. [GNSS follow-up](TODO.md#deferred-gnss-regression) |
| Last validated firmware commit | Stage 5 build. Run `git log -1 --format=%H -- firmware/src/active.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Validate discovery, targeted ping, and sleep/wake on the T096 using iPhone Bluetooth UART. Keep the GNSS investigation deferred. [Stage 5T instructions](../docs/stage-5-active.md#test-on-the-iphone) |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
