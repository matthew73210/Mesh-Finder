# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. |
| Current stage | Stage 5T remains open. Active discovery and BLE-initiated sleep with USER wake passed. Targeted ping failed before transmission. |
| Build status | One Stage 5 T096 UF2 built with pinned nRF Connect SDK v3.4.3 and checked against the application HEX. [Build record](../docs/stage-5-active.md#build-and-verification) |
| Test status | The T096 decoded three zero-hop discovery replies from one role-2 node, kept one table entry, received a signed advert after discovery, and reported zero console drops. The full-key ping command was rejected. The operator confirmed sleep via BLE and wake via USER. [Stage 5T results](../docs/stage-5-active.md#stage-5t-results) |
| Known issues | GNSS reported zero satellites and no fix after 10 minutes outdoors under clear skies despite continuous GNSS updates. Stage 3 previously reported up to 12 satellites. Investigation is deferred. [GNSS follow-up](TODO.md#deferred-gnss-regression) |
| Last validated firmware commit | Stage 5 build. Run `git log -1 --format=%H -- firmware/src/active.c` for its commit. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Diagnose the ping command rejection, then capture a successful `ping_tx` and matching `ping_reply` over iPhone UART. Track the on-screen action request and RSSI attribution follow-up. Keep the GNSS investigation deferred. [Development checklist](TODO.md) |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
