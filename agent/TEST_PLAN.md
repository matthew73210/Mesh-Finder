# Test plan

Append each requested hardware check and its result to the repository-root `results.md`. Include the firmware version and expected observations. Keep raw exports there and record redacted findings in the stage documents.

## Stage 2T · T096 hardware test and console analysis

Flash the Zephyr/NCS UF2, capture the bootloader observations and serial-console lines in [local results.md](../results.md), and review readiness, radio configuration, receive startup, and frame evidence before closing Stage 2T. See the [hardware checkpoint](../docs/stage-2-testing.md).

**Result:** Passed. The physical unit booted the UF2 and reported three received LoRa frames over the console capture. [Stage 2T results](../docs/stage-2-testing.md#result--pass)

## Stage 3T · GNSS, RF and screen hardware test

Flash the Stage 3 UF2 and record startup, screen output, GNSS acquisition, and reception before and after a fix. Paste the result in [local results.md](../results.md). Validate the status screen and verify that each tagged packet has a fresh fix and its own metrics. [Test instructions](../docs/stage-3-zephyr.md#hardware-test)

**Result:** Passed. The console confirmed GNSS and RF acquisition, and the operator confirmed the basic screen worked. [Stage 3T results](../docs/stage-3-zephyr.md#stage-3t-result)

## Stage 4T · Passive discovery and screen hardware test

**Result:** Passed. Five MeshCore adverts yielded two unique nodes, with name extraction and deduplication confirmed on hardware. The operator reported working status and Nodes screens and BLE UART output. The earlier capture passed battery operation and LoRa reception. The amended capture reports zero console drops, advert drops, and rejected adverts. [Stage 4T results](../docs/stage-4-discovery.md#stage-4t-results)

Capture a known node's first advert and a repeat. Verify that the name appears on the Nodes page, the repeat leaves the node count unchanged, and the USER button switches between Nodes and RF/GNSS status. If a relay is available, check the forwarded route marker. Record the paired packet and advert lines alongside the screen observations. [Test instructions](../docs/stage-4-discovery.md#hardware-test)

The Stage 4T run reported zero satellites and no fix after 10 minutes outdoors under clear skies despite continuous GNSS updates. The amended run could not validate position tagging. The GNSS investigation is tracked under Stage 6.2. [GNSS follow-up](../docs/stage-6-gnss.md)

## Stage 5T · Active discovery, targeted ping, and sleep

**Partial pass:** Button discovery, deduplication, targeted ping, and transmit cooldown passed. A separate receiver showed the request and response. The most recent capture did not verify Bluetooth text ping or sleep/wake. [Stage 5T results](../docs/stage-5-active.md#stage-5t-results)

For the retest, capture the `nodes` output, exact BLE ping command, `ping_tx`, and a matching `ping_reply`. Verify a single short-press rotation through the status and action pages, the two-second hold and release prompt, idle return, and the visible cooldown. Confirm selecting Sleep blanks the display and disconnects BLE, then tap USER and reconnect. [Test instructions](../docs/stage-5-active.md#test-on-the-iphone)

The operator confirmed the action-page rotation and hold prompt work and closed Stage 5. The indoor RSSI variation is no longer an open Stage 5 issue.

## Stage 6T · GPS detail and persistent measurement history

Check the color repeater picker with several targets. Verify readable highlights, matching keys, cancel, and confirmation. Check the GPS, satellite, and packet pages. Compare committed record IDs and metrics over Bluetooth and USB serial before and after sleep/wake or reboot. Check cursor pagination and record GPS-tagged samples if the receiver obtains a fix. The status, GPS, satellite, packet and Actions displays, radio reception, storage initialization, and history covering two boot IDs passed. GNSS did not acquire a fix. Repeat the controlled capture for the remaining acceptance checks. [Stage 6T procedure](../docs/stage-6-history.md#stage-6t-test)

Run the tracker against one known repeater. Compare the countdown with the console transmit timestamps, verify that tracking uses the same full key and sends about every 20 seconds on a quiet channel, and find the matched replies in history. Stop during a countdown and confirm no further pings. Verify tracking is off after sleep and wake. Tap through every main page and confirm the last wraps to Nodes. Compare the header voltage and console millivolts with a meter at the battery connector.

## Stage 6.2 · GNSS fix acquisition

Compare Mesh-Finder and a working reference on the same T096 in the same orientation. Compare cold-start and immediate-restart runs separately and record raw NMEA, fix time, satellites used, and C/N₀. Confirm any proposed fix with repeat acquisitions and a newly tagged history record. [Stage 6.2 controlled tests](../docs/stage-6-gnss.md#controlled-hardware-comparisons-required)

For the reference startup UF2, confirm `gnss_start profile=zephcore-fixed-rail rc=0 uart_ready=1` both at boot and after USER wake. Check that `gps` updates advance and record the time to the first valid fix.

The final Stage 6.2 USB export returned 82 of 82 records and matched all 11 historical fixes. The later walk recorded no new tags. The Stage 6.2 USB-only image is superseded because its display supply switch also cut the GNSS main rail.

## Stage 6.3 · UC6580 constellation and acquisition test

Check action page rotation and the hold prompt, then start tracking a known repeater. Walk a route with turns. Observe speed and COG while stationary and walking. Confirm the map waits for spatially separated GPS-tagged replies and compare any estimate against the known position. Send one `data` while tracking to capture receiver readback, observed GGA rate, live fix/signal data, tracker estimate and history. Use matched power and sky for a ZephCore comparison. [Procedure](../docs/stage-6.3-gnss.md#previous-action-cog-and-tracking-retest)

### Native driver retest

Use the standard UF2. Open Sat signals and leave the T096 screen-up on battery. Send one `data` at first live fix or ten minutes. Confirm `driver=gnss-nmea-generic`. Check the fix, used and visible satellites, signal peak, and new GPS-tagged history when packets arrive.

The final USB snapshot was taken before the live fix. It exported all 108 stored records and all 25 matched historical fix rows. The operator then confirmed a fix at about 45 seconds and correct COG in motion. An in-range tracker test, a paired USB/BLE export and a reported idle lockup carry forward. [Stage 6 closeout](../docs/stage-6-history.md#stage-6-closeout)

## Stage 7T · Known-position repeater

Before the walk, run `tests/host/run.sh` for the tracker, survey and diagnostic record checks. Use a route with turns that is not a ring around the start point. Track a stationary repeater of known position from a route with turns and points on more than one side. Check sample and reply counts, fit state, geodetic position, distance and true bearing from a known observer position. Record the ground-truth error, fit residual and fit spread separately. Confirm a fresh GPS fix and use the accepted packet numbers to match GPS-tagged direct history rows. Confirm that the startup and `data` output include the firmware version and `radio profile region=EU868 freq_hz=869618000 bw_khz=62.5 sf=8 cr=4/5 tx_dbm=-9`. Record whether the TX output was measured.

For the `v0.7.5` fixes, flash the new Stage 7 UF2. Confirm startup prints `diag_log init=0`. Run discover, targeted ping and tracking with a repeater in range. Confirm replies continue to add tracker samples after the fifth reply and when standing still. Send `data` and confirm it ends with `data_end status=ok` and no diagnostic rows. Send `diag` and confirm `diag_begin`, `diag_*` rows and `diag_end status=ok`; confirm `diag_log` reports `errors=0` and tracker event rows are present. Reboot, send `diag` again and confirm earlier records remain. Save the exports before sending `clean`. Confirm both return codes are 0 and use `data` and `diag` to check that pre-clean records are gone. New RF or 1 Hz diagnostic records can arrive immediately. Compare timestamps and contents because record IDs can be reused after clearing. Record GNSS fix retention and HDOP from the diagnostic rows. [Log format](../docs/stage-7-localisation.md#persistent-diagnostic-log)

## Prototype evidence and later tests

Stages 0 and 1 validated documentation, repository metadata, and source evidence. Stage 2 completed the reference and standalone builds, static receive-only checks, and host mock checks. See the [Stage 2 build record](../docs/stage-2-build.md). For future runs, record the commit, test conditions, results, and failures. For hardware runs, also record the board revision, firmware versions, regional configuration, and radio gain settings.

Stage 3 passed the standalone build and sanitized host checks for GNSS parsing, fix age and packet association. GNSS and packet reception checks on a physical T096 remain pending. See the [Stage 3 acquisition record](../docs/stage-3-acquisition.md).

| Category | Validation |
| --- | --- |
| Firmware compilation | Build the pinned upstream T096 USB reference and the standalone target. Record the toolchain, dependencies, linker layout, and output size. Verify that the standalone foundation schedules no transmissions. |
| GNSS acquisition | On T096 hardware, verify acquisition, timestamps, fix age and quality, and handling of fix loss and recovery. |
| Packet reception | Check packet metadata, RSSI, and SNR on hardware with a known sender and matching radio settings. Check back-to-back receptions and delayed handling for metric misassociation. |
| Physical transmitter identification | Compare signed adverts sent directly and through a known relay. Include collisions between short identifiers, remaining direct paths, and zero-count floods with different encoded hash sizes. Verify that insufficient evidence yields an ambiguous result. |
| Active discovery | Test discovery against supported repeater and sensor firmware. Test the direct clock/status probe against a supported repeater. Verify tag matching, rejection of relayed replies as direct measurements, separate local and remote SNR, and retry and airtime bounds. |
| Measurement persistence | Check that observations survive restart, and exercise full storage and interrupted writes. |
| Host checks | Run `tests/host/run.sh`. It covers synthetic localisation, unknown power and exponent, an outlier, poor geometry, quality gates, ring rollover and GNSS fix age. |
| Synthetic localisation datasets | Generate known positions and exact or noisy observations. Measure position error against ground truth using predetermined tolerances. |
| Unknown transmitter power | Vary effective reference power while holding position and propagation exponent fixed and compare fitted values to ground truth. |
| Unknown propagation exponent | Vary the exponent and test joint estimation with unknown power under known measurement geometry. |
| Poor measurement geometry | Test collinear, clustered, and sparse samples for ambiguity or appropriately high uncertainty. |
| RSSI noise and outliers | Sweep noise and outlier levels in repeatable synthetic runs and measure position error and failure behaviour. |
| Localisation uncertainty | Compare reported uncertainty to empirical error over repeated synthetic datasets and field trials. |
| Physical field testing | Walk repeatable paths around nodes with known positions. Record environment, ground-truth accuracy, geometry, position error, and uncertainty. |
