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
   - [x] **Stage 4T — passive discovery on the T096.** Five adverts produced two unique nodes. Node names, deduplication, and the status and Nodes screens passed.
5. [x] Active discovery, targeted repeater ping, and USER sleep/wake software. [Stage 5 build record](../docs/stage-5-active.md)
   - [x] Button-triggered discovery and targeted ping, node deduplication, and cooldown enforcement passed on hardware.
   - [x] **Stage 5T — accepted by the operator.** The page rotation and hold prompt worked. Latest Bluetooth text ping and sleep/reconnect observations were unreported. [Stage 5T results](../docs/stage-5-active.md#stage-5t-results)
   - [x] Handle full-key ping commands across BLE fragments and surrounding whitespace. Accept a unique short key or name and report distinct validation errors.
   - [x] Add on-screen actions for discovery, targeted ping, and sleep. Use a short USER press to move and a long press to select or confirm.
   - [x] Put Discover, Ping, and Sleep in the regular page rotation and show the two-second hold and release prompt. Keep the configurable inactivity timeout, automatic action return, and TX countdown.
6. [x] Persistent measurement storage, GPS and packet pages, and Bluetooth history export. [Stage 6 build record](../docs/stage-6-history.md)
   - [x] Add a color repeater picker with confirmation and read-only USB history export.
   - [x] Add single-repeater tracking with an on-device countdown, shared TX limits, and explicit stop.
   - [ ] **Stage 6T — screen readability, repeater selection and tracking, USB export, GPS pages, and persistence across restart.**
7. [ ] Mathematical localisation algorithm.
8. [ ] On-device user interface, including packet detail and satellite information screens.
9. [ ] Hardware validation and field testing.

Stage 5 is closed and Stage 6T hardware testing is pending. [Test instructions](../docs/stage-6-history.md#stage-6t-test)

## Deferred GNSS regression

Stage 4T reported continuous GNSS updates, zero satellites, and no fix after 10 minutes outdoors under clear skies. Stage 3 previously reported up to 12 satellites. Investigate in a later stage.

- [ ] Compare GNSS performance on the same hardware with BLE enabled and disabled.
- [ ] Investigate potential RF interference, power supply noise, and firmware resource conflicts.
- [x] Expose satellite counts for satellites visible and satellites used in the fix.
- [x] Report each satellite's constellation, PRN, C/N0, elevation, and azimuth where the receiver supports those fields.
- [x] Report GNSS fix type, HDOP, and time to first fix.
