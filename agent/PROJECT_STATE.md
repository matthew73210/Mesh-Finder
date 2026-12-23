# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation. Stage 1, MeshCore, ZephCore, and T096 hardware analysis. Stage 2, Zephyr/NCS receive-only firmware foundation. Stage 2T, T096 reception hardware test. Stage 3, GNSS and RF acquisition software and status screen. Stage 3T, physical GNSS, RF and basic display test. Stage 4, passive node discovery and Nodes page. Stage 4T, passive discovery on the T096. |
| Current stage | Stage 4T passed. Stage 5 awaits approval. |
| Build status | Regular and pairing-diagnostic T096 UF2s built with pinned nRF Connect SDK v3.4.3. [Build record](../docs/stage-4-bluetooth.md#build-verification) |
| Test status | Five MeshCore adverts produced two unique nodes. Advert decoding, node names, deduplication, and the status and Nodes screens passed. BLE UART, battery operation, and LoRa reception passed. The amended run reported zero console drops, advert drops, and rejected adverts. [Stage 4T results](../docs/stage-4-discovery.md#stage-4t-results) |
| Known issues | GNSS reported zero satellites and no fix after 10 minutes outdoors under clear skies despite continuous GNSS updates. Stage 3 previously reported up to 12 satellites. Investigation is deferred. [GNSS follow-up](TODO.md#deferred-gnss-regression) |
| Last validated firmware commit | Stage 4 pairing diagnostics build, `previous project revision`. |
| Validated Git baseline | Stage 2T result `previous project revision`. |
| Next action | Stage 5 covers active discovery and targeted ping after approval. Keep the GNSS investigation deferred. [Development checklist](TODO.md) |

Repository object format is SHA-256. The [ZephCore evaluation](ARCHITECTURE.md#zephcore-evaluation) records the current foundation decision. Both upstream revisions are recorded in [REFERENCES.md](REFERENCES.md).
