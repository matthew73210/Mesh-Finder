# Development checklist

0. [x] Repository and agent initialisation.
1. [x] Upstream MeshCore, mandatory ZephCore assessment, and T096 hardware analysis. [Pinned assessment](ARCHITECTURE.md#zephcore-evaluation)
2. [x] Zephyr/NCS firmware foundation, compilation, and T096 UF2 validation.
   - [x] **Stage 2T — T096 hardware test and console analysis.** Verified UF2 boot, console, receiver startup, and LoRa PHY reception. [Hardware test result](../docs/stage-2-testing.md#result--pass)
3. [x] GNSS and RF measurement acquisition on the Zephyr/NCS foundation, with a status screen.
   - [x] **Stage 3T — GNSS, RF and screen hardware test.** [Hardware test result](../docs/stage-3-zephyr.md#stage-3t-result)
4. [x] Passive node discovery and T096 Nodes page. [Stage 4 build record](../docs/stage-4-discovery.md)
   - [x] Bluetooth LE survey console for iPhone testing. [Connection instructions](../docs/stage-4-bluetooth.md)
   - [x] iPhone BLE advertising and connection.
   - [ ] PIN timing, iPhone authentication, and UART receipt. The PIN appeared on the original UF2 after the first report of a missing PIN. [Pairing retest](../docs/stage-4-bluetooth.md#missing-pin-retest)
   - [ ] **Stage 4T — discovery, screen, and iPhone Bluetooth hardware test.**
5. [ ] Active discovery and pinging.
6. [ ] Persistent measurement storage.
7. [ ] Mathematical localisation algorithm.
8. [ ] On-device user interface, including packet detail and satellite information screens.
9. [ ] Hardware validation and field testing.

Stage 4 software is complete. Stage 4T hardware testing is pending. [Test instructions](../docs/stage-4-discovery.md#hardware-test)
