# Development checklist

0. [x] Repository and agent initialisation.
1. [x] Upstream MeshCore, mandatory ZephCore assessment, and T096 hardware analysis. [Pinned assessment](ARCHITECTURE.md#zephcore-evaluation)
2. [x] Zephyr/NCS firmware foundation, compilation, and T096 UF2 validation.
   - [x] **Stage 2T — T096 hardware test and console analysis.** Verified UF2 boot, console, receiver startup, and LoRa PHY reception. [Hardware test result](../docs/stage-2-testing.md#result--pass)
3. [x] GNSS and RF measurement acquisition on the Zephyr/NCS foundation, with a status screen.
   - [x] **Stage 3T — GNSS, RF and screen hardware test.** [Hardware test result](../docs/stage-3-zephyr.md#stage-3t-result)
4. [x] Passive node discovery and T096 Nodes page. [Stage 4 build record](../docs/stage-4-discovery.md)
   - [x] Bluetooth LE survey console for iPhone testing. [Connection instructions](../docs/stage-4-bluetooth.md)
   - [x] iPhone BLE advertising, connection, and UART streaming (5,659 bytes).
   - [x] Battery-powered operation and LoRa reception with zero console drops.
   - [ ] **Stage 4T — passive discovery on the T096.** Capture a known advert and a repeat. Verify the node appears on screen and the repeat leaves the node count steady.
5. [ ] Active discovery and pinging.
6. [ ] Persistent measurement storage.
7. [ ] Mathematical localisation algorithm.
8. [ ] On-device user interface, including packet detail and satellite information screens.
9. [ ] Hardware validation and field testing.

Stage 4T remains open for passive discovery. [Test instructions](../docs/stage-4-discovery.md#hardware-test)

## Deferred GNSS regression

Stage 4T reported continuous GNSS updates, zero satellites, and no fix after 10 minutes outdoors under clear skies. Stage 3 previously reported up to 12 satellites. Investigate in a later stage.

- [ ] Compare GNSS performance on the same hardware with BLE enabled and disabled.
- [ ] Investigate potential RF interference, power supply noise, and firmware resource conflicts.
- [ ] Expose satellite counts for satellites visible and satellites used in the fix.
- [ ] Report each satellite's constellation, PRN, C/N0, elevation, and azimuth where the receiver supports those fields.
- [ ] Report GNSS fix type, HDOP, and time to first fix.
