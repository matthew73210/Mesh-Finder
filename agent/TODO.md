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
   - [x] Add 20-second single-repeater tracking with an on-device countdown and explicit stop.
   - [x] Make the main pages wrap and add measured battery voltage to the screen header.
   - [x] Verify storage initialization and history readback covering two boot IDs on the T096.
   - [x] Add a consolidated `data` export with GPS-tagged and RF-only measurements.
   - [x] Verify a complete USB `data` export and saved fix rows on the T096. Bluetooth export retest remains open.
   - [x] **Stage 6T closed by operator acceptance with field follow-ups.** [Closeout](../docs/stage-6-history.md#stage-6-closeout)
   - [x] **Stage 6.2 results recorded.** Saved fixes passed USB readback. Intermittent acquisition carries into Stage 6.3. [GNSS investigation](../docs/stage-6-gnss.md)
   - [x] **Stage 6.3 native-driver fix and COG confirmed by the operator.** [GNSS retest](../docs/stage-6.3-gnss.md#native-driver-field-result)
7. [ ] On-device localisation. The GPS-tagged direct-reply estimator is implemented. Stage 7T field validation remains open. [Stage 7 build](../docs/stage-7-localisation.md)
   - [x] Add Kconfig region, frequency and TX power options, and print firmware version and radio profile in startup and `data`. [ADR-016](DECISIONS.md#adr-016)
   - [x] Add host checks for the tracker model and survey fix age. Run with `tests/host/run.sh`.
   - [x] Clean Stage 6.3 logs; print tracker samples oldest first; show storage errors on screen.
   - [x] Note tracker RAM retention, radio profile fields and route guidance in the Stage 7 documents.
   - [x] Show tracker ping events and collection count on screen. [Stage 7 `v0.7.1` build](../docs/stage-7-localisation.md#verification) ready for retest.
   - [x] Make Bluetooth an off-by-default build option (`CONFIG_MESH_FINDER_BLE`) with a GNSS warning in Kconfig, build log and startup. Build the `v0.7.2` no-Bluetooth GNSS test UF2 with the standard `gnss-nmea-generic` driver. [Build](../docs/stage-6.3-gnss.md#no-bluetooth-gnss-test-build-v072)
   - [x] Log GNSS, position, satellite, counter, battery and tracker data to a 320 KiB flash diagnostic ring at 1 Hz, and include it in `data`. Build the `v0.7.3` test UF2. [Persistent diagnostic log](../docs/stage-7-localisation.md#persistent-diagnostic-log)
   - [x] Fix the `v0.7.3` no-Bluetooth `Random error` by enabling the nRF entropy driver, and erase stale application bytes when the diagnostic partition has no FCB header. Build the Stage 7 `v0.7.4` UF2. [Stage 7T follow-up](../docs/stage-7-localisation.md#stage-7t-follow-up-capture)
   - [x] Test the `v0.7.4` no-Bluetooth build on the T096: discover, ping and track without `Random error`. The capture confirmed `diag_log init=0` and active requests; GNSS still lost fix and tracker samples stopped at 5. [Capture](../docs/stage-7-localisation.md#stage-7t-capture-from-v074)
   - [x] Check the `v0.7.4` diagnostic log on hardware: `diag_log init=0`, but 4-byte unaligned records failed writes (`diag_errors=626`), tracker event rows were missing, and `data_end` reported `incomplete`.
   - [x] Fix the `v0.7.4` capture issues: accept every eligible tracker reply (remove the 10 m spacing gate), pad diagnostic records to 4 bytes, complete `data_end` on record counts, remove diagnostic rows from `data`, and add `diag [after_id]` and `clean`. Build the Stage 7 `v0.7.5` UF2. [Build](../docs/stage-7-localisation.md#verification)
   - [ ] Test the `v0.7.5` build: confirm tracker samples pass 5, `data_end status=ok` without diagnostic rows, `diag_end status=ok` with `diag_log errors=0` and tracker events, records survive reboot, and `clean` removes prior records from both stores.
   - [ ] If `v0.7.4` GNSS is still weak, build and test a screen/backlight auto-off variant (ZephCore uses 10 s) and an optional CWOUT interference diagnostic. Compare with the screen on, same boot and position. [Remaining candidates](../docs/stage-6.3-gnss.md#possible-issues-and-remedies-after-reference-review)
   - [ ] Recheck tracker ping cadence, on-screen ping events and estimated distance with a fresh fix and two-sided route.
   - [ ] Check whether the HDOP limit of 4 or the walked route blocked the estimate in the field log.
   - [x] Prepare the Stage 8 `main.c` split plan. [Split plan](MAIN_SPLIT_PLAN.md)
   - [ ] Review the fit search and acceptance limits. Host tests showed a wrong `solved` result near a walked-area corner and a second exact solution for points on one circle.
   - [ ] Measure the TX output at the default −9 dBm chip setting, or record it as unverified in the Stage 7T log.
   - [ ] **Stage 7T — test position, distance, bearing and estimate spread against a known repeater.**
8. [ ] On-device user interface, including packet detail and satellite information screens.
9. [ ] Hardware validation and field testing.

Stage 6 is closed with the field follow-ups below. Stage 7T awaits hardware results in the local `results.md`. [Issue tracker](ISSUE_TRACKER.md) records the Stage 7 review items.

<a id="deferred-gnss-regression"></a>

## Stage 6.2 · GNSS fix acquisition

Stage 4T reported continuous GNSS updates, zero satellites, and no fix after 10 minutes outdoors under clear skies. Stage 3 previously reported up to 12 satellites. Stage 6T confirmed continued no-fix with visible satellites. [Source investigation](../docs/stage-6-gnss.md)

- [x] Compare Mesh-Finder GNSS source with pinned MeshCore, ZephCore, and the Heltec schematic.
- [x] Document what the UC6580 searches for, how it can reuse orbital data, and how the T096 powers the backup pin.
- [x] Adapt the pinned ZephCore T096 rail and 10 ms settle interval and build a comparison UF2.
- [x] Capture the reference startup result. Rail/reset setup passed and GNSS acquisition still failed.
- [x] Build a USB-only diagnostic image that parks the other board subsystems before releasing GNSS reset.
- [x] Compare the ZephCore patch and board startup with the compiled Mesh-Finder image and adopt the T096 DC/DC settings.
- [x] Confirm a physical fix on the DC/DC build. First fix was 129.018 seconds and the device counted 11 tagged packets.
- [x] Match all 11 stored fix IDs to packet IDs in the USB export.
- [x] Identify the shared Vext rail on the schematic and move the GNSS comparison into Stage 6.3.

## Stage 6.3 · UC6580 configuration and acquisition

- [x] Audit ZephCore and MeshCore startup, lifetime of displayed positions, and configuration commands against Heltec and Unicore sources.
- [x] Keep the display at full brightness while awake and bundle all GNSS test output in `data` on the standard build.
- [x] Add receiver identity and mask readback, raw NMEA and RF signal diagnostics. Preserve the receiver constellation configuration.
- [x] Parse UC6580 satellite and signal IDs, including NavIC and SBAS reports, and make live fix status independent of stale GGA counters.
- [ ] Compare live fix behavior with the working ZephCore build.
- [x] Confirm a new hardware fix and 14 GPS-tagged packets on the standard Stage 6.3 build.
- [ ] Verify sustained fix retention on the native driver. Stage 7T capture again shows blank C/N0, `measured=0`, low peak C/N0 and fix loss. [Follow-up](../docs/stage-6.3-gnss.md#stage-7t-gnss-follow-up)
- [ ] Test GNSS fully outdoors in open sky, screen toward the sky and antenna bracket clear of metal. Record placement and capture `data` at 1 minute and at first fix or 5 minutes.
- [ ] Inspect the GNSS antenna resistor and LDS bracket connection. Try a suitable external L1/L5 antenna if open-sky reception stays weak, and consider Heltec's UC6580 clear/reset firmware before re-flashing Mesh-Finder.
- [x] Restore separate action pages and the hold prompt. Add independent COG reporting, 10 Hz request with readback, and a provisional tracker map.
- [ ] Verify the picker, 20-second cadence and tracker estimate with an in-range known repeater. The final field run had no selectable node.
- [ ] Compare verified cold starts and immediate restarts with a working reference.
- [x] Analyse the 43-second retest. Record 1 Hz GGA, two FAIL replies, and no measured signals at export.
- [x] Keep acquisition read-only and gate rate changes on sustained fix and readback. Show measured satellites in the shorter screen rotation.
- [x] Restore the official Zephyr generic driver and retain Sat signals using its satellite callback.
- [x] Observe native acquisition and correct course while moving. Operator reported a fix in about 45 seconds.
- [ ] Read the enabled constellation and frequency mask and capture any ephemeris diagnostics.
- [ ] Obtain paired raw NMEA runs and isolate power-up timing or RF variables.
- [ ] Compare GNSS performance on the same hardware with BLE enabled and disabled. The default build from `v0.7.2` onward has Bluetooth off; enable it with `CONFIG_MESH_FINDER_BLE=y` for the paired comparison.
- [ ] Investigate potential RF interference, power supply noise, and firmware resource conflicts.

## Field follow-ups carried forward

- [ ] Reproduce the reported lockup after about 20 minutes idle. Record the active page and transport and whether USER and USB respond. No lockup-time capture is available.
- [ ] Compare USB and iPhone BLE exports on the native build across a deliberate sleep/wake or reboot.
- [ ] Verify circular flash history on the physical T096 under sustained input. Rotation and torn-write recovery passed with simulated NOR flash.
