# Stage 7 · Localisation from direct ping replies

Select a stationary repeater on Track, then open Track map. After enough usable replies, the page shows estimated horizontal distance and true bearing or a turn relative to Course Over Ground. The north-up ring puts the current T096 fix in cyan and the estimated repeater in amber. The Bluetooth or USB `data` export includes estimated latitude and longitude and the diagnostics below. The 20-second tracker uses the existing targeted ping path and the official Zephyr GNSS driver.

The tracker keeps its samples in RAM. Sleep, wake or reboot clears the set and the estimate. The radio region preset, frequency and chip TX power are build options. Startup and `data` print `firmware version=...` and `radio profile region=... freq_hz=... bw_khz=... sf=... cr=... tx_dbm=...`. The default is EU/UK 868 MHz at 869.618 MHz with −9 dBm at the SX1262, before the FEM. This output power has not been measured. Do not change it during one tracking session; the fit estimates reference RSSI for the samples it holds. Confirm the local rule and antenna gain before raising it.

## Measurement and model

The estimator receives only matched direct replies to the selected target's tracker pings. A reply is eligible if the existing packet observation supplied a fresh GNSS tag and HDOP is greater than zero and at most 4. A new point must be at least 10 m from each retained point. The tracker keeps up to 24 samples in RAM and starts a fresh set for each target selection. Packet history continues to preserve RF-only observations and records that the estimator skipped.

We project coordinates into a local east/north plane. The fit estimates horizontal position, effective reference RSSI at 1 m and the path-loss exponent. At each position candidate, bounded robust regression fits the two radio parameters in the model `RSSI = reference - 10 × exponent × log10(distance in metres)`. The exponent ranges from 1 to 5. The distance term has a 5 m floor, and residuals above 4 dB have reduced influence. A coarse search and three refinements evaluate the fit. Round-trip time and SNR remain in the observations. Range comes from the fitted position and current GNSS position. [RSS localisation with unknown path loss and power](https://pmc.ncbi.nlm.nih.gov/articles/PMC5038730/)

The fit requires at least eight independent positions with two-dimensional coverage. A poor residual, an exponent pinned at a bound, a broad alternative region, or a plausible solution at the search boundary suppresses the estimate. The reported spread in metres measures the range of nearby grid candidates that fit almost as well. It is an approximate model diagnostic with no calibrated confidence level. Terrain, obstructions, antenna orientation and reflections can bias the entire fit. The map withholds bearing guidance inside the estimated spread and withholds relative turns while stationary. It hides an estimate after five minutes without a new usable point. Walk a route that is not a ring around the start point: samples on one circle have a second exact solution when reference RSSI and exponent are free. A target near the edge of the walked area can also attract a wrong fit that still reports `solved`; check the residual and spread before trusting a corner estimate.

## Console output

- `track_fit` names the selected repeater and gives the sample count, replies and fit state. `collecting`, `poor-geometry`, `poor-fit` and `ambiguous` distinguish why a position is unavailable.
- `track_position` gives the estimated absolute position, spread, exponent, effective reference RSSI, robust residual and inlier count when a current solution exists.
- `track_samples` lists the accepted packet numbers from the current boot. Look for their matching `history` and `history_fix` rows.
- `track_map` gives current-fix availability, horizontal range, true bearing and relative turn. Distance or bearing equal to `-1` is unavailable.

## Verification

Sanitized host checks recovered two noise-free synthetic targets within 0.7 m using different unknown effective power and propagation exponents. A 21-sample route with up to 2 dB of regular perturbation and a 19 dB outlier recovered the synthetic target within 2.2 m. These errors apply to the generated model. The checks also covered straight and distant paths, high noise, GPS quality gating, duplicate positions, sample rollover, longitude wrapping, bearing and COG, and suppressing guidance inside the spread or after expiry. Physical accuracy remains open.

The Tracker and Track map screens show recent ping events and the collected sample count. While collecting, Track map shows `Points n/8`.

The T096 image built with nRF Connect SDK v3.4.3. Flash use was 268,944 bytes and RAM use was 150,724 bytes. The 538,112-byte UF2 matches the application HEX at `0x26000–0x67aff`, below the survey history partition. SHA-256 is `915940b9e7760cfdd3e63d3b91c1e6c7ddb9fe67d38b31ca44fec656b37c3959`.

Stage 7 firmware `v0.7.0` adds the firmware version line and radio profile options. It was built with the same NCS v3.4.3 workspace. Flash use is 269,344 bytes and RAM use is 150,724 bytes. The 539,136-byte UF2 covers `0x26000–0x67cff`, below the survey history partition. SHA-256 is `cc6d957b70e03e38f16cf99823450d86d7733a9cc7cc35039e91ff7cd5e43e1a`.

The Stage 7 `v0.7.1` image (firmware `0.7.1`) adds on-screen ping events on the Tracker and Track map screens and a `Points n/8` count while collecting. It was built with the same NCS v3.4.3 workspace. Flash use is 269,472 bytes and RAM use is 150,724 bytes. The 539,136-byte UF2 covers `0x26000–0x67cff`, below the survey history partition. SHA-256 is `1393babfbceb0d0cb8fce4a72eac5aa999b0d71834506ce9d56167e78116f26f`. It is not yet hardware tested.
