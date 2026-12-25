# Stage 7 · Localisation from direct ping replies

Select a stationary repeater on Track, then open Track map. After enough usable replies, the page shows estimated horizontal distance and true bearing or a turn relative to Course Over Ground. The north-up ring puts the current T096 fix in cyan and the estimated repeater in amber. The Bluetooth or USB `data` export includes estimated latitude and longitude and the diagnostics below. The 20-second tracker uses the existing targeted ping path and the official Zephyr GNSS driver.

The live tracker estimator keeps up to 24 samples in RAM. Sleep, wake or reboot clears the live set and the estimate. Firmware `0.7.3` and later also writes a 1 Hz diagnostic log to a separate 320 KiB flash partition. The log keeps GNSS state, position, satellites, counters, battery and tracker data. Use `diag [after_id]` to export the stored log; `clean` erases the stored packet history and diagnostic log. [Persistent diagnostic log](#persistent-diagnostic-log)

The radio region preset, frequency and chip TX power are build options. Startup and `data` print `firmware version=...` and `radio profile region=... freq_hz=... bw_khz=... sf=... cr=... tx_dbm=...`. The default is EU/UK 868 MHz at 869.618 MHz with −9 dBm at the SX1262, before the FEM. This output power has not been measured. Do not change it during one tracking session; the fit estimates reference RSSI for the samples it holds. Confirm the local rule and antenna gain before raising it.

## Measurement and model

The estimator receives only matched direct replies to the selected target's tracker pings. A reply is eligible if the existing packet observation supplied a fresh GNSS tag and HDOP is greater than zero and at most 4. Every eligible reply adds a sample, including replies close to an earlier point or at the same position, so replies from the target are not lost while the operator is stationary. The tracker keeps up to 24 samples in RAM and starts a fresh set for each target selection. Packet history continues to preserve RF-only observations and records that the estimator skipped.

We project coordinates into a local east/north plane. The fit estimates horizontal position, effective reference RSSI at 1 m and the path-loss exponent. At each position candidate, bounded robust regression fits the two radio parameters in the model `RSSI = reference - 10 × exponent × log10(distance in metres)`. The exponent ranges from 1 to 5. The distance term has a 5 m floor, and residuals above 4 dB have reduced influence. A coarse search and three refinements evaluate the fit. Round-trip time and SNR remain in the observations. Range comes from the fitted position and current GNSS position. [RSS localisation with unknown path loss and power](https://pmc.ncbi.nlm.nih.gov/articles/PMC5038730/)

The fit requires at least eight positions with two-dimensional coverage. The model has four unknowns: horizontal position (two values), reference RSSI and path-loss exponent. Two replies give only two equations and cannot start a position estimate. Eight positions give redundancy for the robust fit. A poor residual, an exponent pinned at a bound, a broad alternative region, or a plausible solution at the search boundary suppresses the estimate. The reported spread in metres measures the range of nearby grid candidates that fit almost as well. It is an approximate model diagnostic with no calibrated confidence level. Terrain, obstructions, antenna orientation and reflections can bias the entire fit. The map withholds bearing guidance inside the estimated spread and withholds relative turns while stationary. It hides an estimate after five minutes without a new usable point. Walk a route that is not a ring around the start point: samples on one circle have a second exact solution when reference RSSI and exponent are free. A target near the edge of the walked area can also attract a wrong fit that still reports `solved`; check the residual and spread before trusting a corner estimate.

## Console output

- `track_fit` names the selected repeater and gives the sample count, replies and fit state. `collecting`, `poor-geometry`, `poor-fit` and `ambiguous` distinguish why a position is unavailable.
- `track_position` gives the estimated absolute position, spread, exponent, effective reference RSSI, robust residual and inlier count when a current solution exists.
- `track_samples` lists the accepted packet numbers from the current boot. Look for their matching `history` and `history_fix` rows.
- `track_map` gives current-fix availability, horizontal range, true bearing and relative turn. Distance or bearing equal to `-1` is unavailable.
- The persistent log adds `diag_gnss`, `diag_signal`, `diag_counters`, `diag_position`, `diag_satellites`, `diag_track_event`, `diag_track_fit`, `diag_track_position`, `diag_track_map` and `diag_track_samples`. Every `diag_*` line carries its log `id`, `boot` and `t_ms`.
- `data` prints firmware, radio, GNSS, tracker, node, satellite and stored packet history. It no longer includes the diagnostic log. `diag [after_id]` exports stored diagnostic records in pages and ends with `diag_end`. `clean` erases the packet history and diagnostic log and resets their counts.

<a id="persistent-diagnostic-log"></a>

## Persistent diagnostic log

Firmware `0.7.3` and later writes diagnostic data to flash at up to one record per second while awake. The records use a separate 320 KiB Flash Circular Buffer partition at `0x70000–0xbffff` with checksums and oldest-sector rotation. The 64 KiB packet history at `0xc0000` is unchanged. The application partition is now `0x26000–0x6ffff` (296 KiB); settings, filesystem and UF2 regions are unchanged.

Firmware `0.7.4` formats this partition on its first open if FCB finds no matching magic (`-ENOMSG`). The partition was cut from the old application area, so the first `v0.7.3` boot found old firmware bytes there and refused to start the log. After a valid FCB header exists, later boots keep their records.

Firmware `0.7.5` pads every diagnostic record to a multiple of 4 bytes. The nRF flash driver rejects writes whose length is not a multiple of 4. In `v0.7.4`, records with some satellite counts and every tracker event record failed to write, which caused `diag_errors`, missing log IDs and no `diag_track_event` rows. The padding is included in the record length and checksum.

Each periodic record contains the GNSS status and position fields, signal summary, counters, battery voltage and up to 128 satellite rows in compact form. The satellite token is `system:prn:cn0:elevation:azimuth:tracked:raw_tracked:corrected`; `cn0` is `NA` without a measured signal. While tracking, the same record also holds the fit state, sample count, replies, sent count, fit parameters and map fields.

A tracker event record is written at start, stop and after each matched reply. It contains the full target key, the current tracker snapshot and the accepted packet list (oldest first). Periodic records carry the tracker summary; the key and sample list are in the event records. Tracker data is therefore retained after a reboot even though the live estimator still resets.

A periodic record with 42 satellites is about 460 bytes after padding. The 320 KiB partition holds about 700 periodic records, or about 12 minutes at 1 Hz, plus tracker events. The oldest records are overwritten when the log is full. At 1 Hz, each flash sector is erased about once every 12 minutes of continuous logging. This is a diagnostic ring, not an unbounded archive.

The header prints `diag_log init=... records=... errors=...`. `diag [after_id]` exports the stored log and ends with `diag_end status=... records=... after=... stored=... rc=...`. `data` no longer includes diagnostic records and ends with `data_end status=... records=... expected=... rc=...`. USB export advances every 10 ms per record; Bluetooth uses 100 ms with queue room checks. New diagnostic writes pause while a `data` or `diag` export is active so rotation cannot remove records during the export. A non-zero `diag_log` init or `diag_errors` value also sets `ST` on the status screen.

## Stage 7T follow-up capture

The field capture is from the `v0.7.3` no-Bluetooth image. It confirms two failures.

- `diag_log init=-35` is `-ENOMSG` from `fcb_init()`. The new diagnostic partition held old application bytes, not FCB data. `data_end status=diag-unavailable` stopped the export from reading diagnostic records.
- Discover, ping and tracker requests reached `sys_csrand_get()` and failed before transmit. The screen showed `Random error`. The no-Bluetooth build had no entropy driver, so its PSA CSPRNG had no entropy source.

The unit still received classic signed adverts. The 128 history records are from earlier boots and include older discovery and ping replies; the newest boot in this export held signed adverts and RF-only rows. GNSS at export was `no-fix` after 173 updates, with 45 visible satellites, 45 signal rows, 6 measured signals, peak C/N0 26 dB-Hz and boot peak 42 dB-Hz. No current fix row was present.

## Stage 7T capture from v0.7.4

The field capture is from the `v0.7.4` no-Bluetooth image. It confirms the previous fixes: startup prints `diag_log init=0`, discover, ping and tracking transmit without `Random error`, and replies arrive. It also shows four problems fixed in `v0.7.5`.

- Boot 131 received ten matched ping replies. The tracker counted nine replies and 25 sends, but `diag_track_fit` stayed at `samples=5 next=5`. The 10 m minimum spacing rejected replies near earlier points after the operator stopped moving.
- `diag_errors` reached 626 and the 69 stored records had large ID gaps with no tracker event rows. Some record lengths were not multiples of 4 bytes, and the nRF flash driver rejects such writes.
- `data_end` reported `incomplete` even though the exported counts matched. `diag_log_last_id()` included IDs from failed writes that never produced a record.
- The operator asked for the diagnostic log to leave the `data` export and for a command to clear stored data. `v0.7.5` adds `diag [after_id]` and `clean`.

GNSS found fixes but still lost them. Some 1 Hz records had `fix=0` between fresh fixes, and measured signals ranged from 3 to 13 with peak C/N0 between 16 and 72 dB-Hz. The capture used fixes with HDOP 0.9–4.6.

### Accuracy

GNSS horizontal accuracy is not measured directly. With typical per-satellite error of 3–5 m, HDOP 1 gives about 3–5 m and HDOP 4 about 12–20 m. The tracker adds RSSI model and environment error, so its real accuracy is limited by the GNSS position error and is not established by field data yet. The host checks recover 0.7–2.2 m only under the generated model. No field estimate has been checked against a known repeater position.

## Verification

Sanitized host checks recovered two noise-free synthetic targets within 0.7 m using different unknown effective power and propagation exponents. A 21-sample route with up to 2 dB of regular perturbation and a 19 dB outlier recovered the synthetic target within 2.2 m. These errors apply to the generated model. The checks also covered straight and distant paths, high noise, GPS quality gating, duplicate positions, sample rollover, longitude wrapping, bearing and COG, and suppressing guidance inside the spread or after expiry. Physical accuracy remains open.

The Tracker and Track map screens show recent ping events and the collected sample count. While collecting, Track map shows `Points n/8`.

The T096 image built with nRF Connect SDK v3.4.3. Flash use was 268,944 bytes and RAM use was 150,724 bytes. The 538,112-byte UF2 matches the application HEX at `0x26000–0x67aff`, below the survey history partition. SHA-256 is `915940b9e7760cfdd3e63d3b91c1e6c7ddb9fe67d38b31ca44fec656b37c3959`.

Stage 7 firmware `v0.7.0` adds the firmware version line and radio profile options. It was built with the same NCS v3.4.3 workspace. Flash use is 269,344 bytes and RAM use is 150,724 bytes. The 539,136-byte UF2 covers `0x26000–0x67cff`, below the survey history partition. SHA-256 is `cc6d957b70e03e38f16cf99823450d86d7733a9cc7cc35039e91ff7cd5e43e1a`.

The Stage 7 `v0.7.1` image (firmware `0.7.1`) adds on-screen ping events on the Tracker and Track map screens and a `Points n/8` count while collecting. It was built with the same NCS v3.4.3 workspace. Flash use is 269,472 bytes and RAM use is 150,724 bytes. The 539,136-byte UF2 covers `0x26000–0x67cff`, below the survey history partition. SHA-256 is `1393babfbceb0d0cb8fce4a72eac5aa999b0d71834506ce9d56167e78116f26f`.

The Stage 7 `v0.7.3` image (firmware `0.7.3`) adds the persistent diagnostic log and keeps Bluetooth off by default. It uses nRF Connect SDK v3.4.3 for `heltec_t096`. Flash use is 163,560 bytes and RAM use is 125,636 bytes. The 327,168-byte UF2 covers `0x26000–0x4df00`, below the diagnostic partition, and has SHA-256 `867dc83d1338e3d2136b83bd617ccd3b5384dee0e8cfda7bba238524493ebe4d`. The optional Bluetooth-on build uses 277,704 bytes of flash (91.6% of the 296 KiB application partition) and 163,844 bytes of RAM; its UF2 covers `0x26000–0x69d00`. The field test showed `Random error` on active requests and `diag_log init=-35`, so this image is superseded by `v0.7.4`.

The Stage 7 `v0.7.4` image (firmware `0.7.4`) fixes both `v0.7.3` failures. It enables `CONFIG_ENTROPY_GENERATOR` and `CONFIG_ENTROPY_NRF5_RNG` so `sys_csrand_get()` uses the nRF hardware entropy source without Bluetooth, and it erases stale application bytes when the diagnostic partition has no FCB header. It uses nRF Connect SDK v3.4.3 for `heltec_t096`. Flash use is 171,092 bytes and RAM use is 126,596 bytes. The 342,528-byte UF2 covers `0x26000–0x4fd00`, below the diagnostic partition, has SHA-256 `b1d7f4ddf0bad098a53867581d8befe3eb4e5e2716cdf53113bb8ae86a8ef1db`, and is kept at `build/stage-7/Mesh-Finder-T096-zephyr-stage7-v0.7.4.uf2`. The optional Bluetooth-on build uses 277,768 bytes of flash (91.6% of the 296 KiB application partition) and 163,844 bytes of RAM; its UF2 covers `0x26000–0x69e00`. Both builds link `random_entropy_device.c` with `CONFIG_HARDWARE_DEVICE_CS_GENERATOR=y`; the 41 host checks pass. The field capture above verifies the fixes and records the remaining issues.

The Stage 7 `v0.7.5` image (firmware `0.7.5`) keeps every eligible tracker reply, pads diagnostic records to 4 bytes so flash writes succeed, fixes `data_end` completion, removes diagnostic records from `data`, and adds `diag [after_id]` and `clean`. It uses nRF Connect SDK v3.4.3 for `heltec_t096`. Flash use is 171,792 bytes and RAM use is 126,596 bytes. The 344,064-byte UF2 covers `0x26000–0x4ffff`, below the diagnostic partition, has SHA-256 `7626f03158678654013385c8c43f3a336c3034ca729c63b452598fc0a6d136d5`, and is kept at `build/stage-7/Mesh-Finder-T096-zephyr-stage7-v0.7.5.uf2`. The optional Bluetooth-on build uses 278,468 bytes of flash (91.87% of the 296 KiB application partition) and 163,844 bytes of RAM; its UF2 covers `0x26000–0x69fff`. Both builds keep the entropy driver enabled; the 44 host checks pass. Hardware verification of `v0.7.5` is pending.
