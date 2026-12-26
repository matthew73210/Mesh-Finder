# General review · 2026-12-25

This is a historical snapshot. See the [issue tracker](../../ISSUE_TRACKER.md) and [shared handoff](../../README.md) for current status.

Scope: repository state, agent documents, firmware sources under `firmware/src`, board files, and build configuration. Read-only review. No build, flash, or test was run.

## Summary

The project is well recorded and the firmware is structured clearly for a bare-metal Zephyr application. Stage 7 localisation is built and the Stage 7T field test is pending. The main risks are field validation, documentation drift, and a few process items rather than code defects.

## Process and repository state

| Area | Finding | Suggested action |
| --- | --- | --- |
| Log hygiene | The new log text is a raw `script` capture with ANSI escape codes and shell prompts. | Clean the logs to plain console lines and redact local paths and user names. |
| README drift | `README.md` still says "Stage 6 adds ... Stage 6T hardware validation is pending". Stage 6 is closed and Stage 7 is built. | Update the README status to match `PROJECT_STATE.md`. |
| References drift | `REFERENCES.md` says Stage 6.3 adapts the NCS `gnss_nmea_generic.c` driver. ADR-014 restored the SDK driver directly and the firmware has no copied driver. | Confirm whether the copied driver note and `firmware/licenses/Zephyr-LICENSE.txt` are still needed. |
| Tests | The localisation host checks described in `docs/stage-7-localisation.md` have no test folder in the repository. | Add the host test source so the checks can be repeated. |
| Tracked noise | `firmware/.DS_Store` is present in the tree. | Keep OS metadata out of version control. |
| Stage rule | Stage 7 is complete in code but Stage 7T is open. | Do not start Stage 8 before the Stage 7T field result and operator approval. |

## Firmware review

### Localisation (`firmware/src/tracker_position.c`)

- Model and gating match the Stage 7 document: at least 8 GPS-tagged direct replies, HDOP 1–40, 10 m minimum spacing, 24-sample ring, 20 km bound, 5 m distance floor, exponent bounded 1–5.
- Fitting is done on the main thread on each new sample: 289 coarse points plus three 7×7 refinements, each with 4 regression passes over up to 24 samples. This is small, but it runs in the main loop and may delay packet dequeuing briefly. Check main-loop latency on hardware.
- `track_samples` prints samples in ring order, so after rollover the list is not in age order. This is cosmetic but can confuse field matching.
- The reported spread is a grid diagnostic, not a confidence value. The document states this correctly. Keep the same wording in the UI.
- Ring overwrite needs extra care in the field: once full, the oldest point is replaced, so old multipath spots drop out silently.

### Main loop (`firmware/src/main.c`, 2022 lines)

- The single main thread owns radio, storage, UI, BLE commands and the tracker. The state is easy to follow, but the file is large and the next UI stage will make it larger. Consider splitting out the console/export and UI code when Stage 8 starts.
- Radio listen settings are hardcoded to 869.618 MHz, BW 62.5 kHz, SF8, CR 4/5, with `tx_power = -9`. No region or airtime policy is configurable yet. Confirm this is acceptable for the operating region before field use of active TX.
- Exchange timeouts, cooldown and quiet-channel delay (750 ms) are consistent with the documents. A failed tracked ping advances the next slot and does not burst, as stated.
- `receive_frame` copies only advert or active-reply candidates into the bounded queue. Size checks in `meshcore_advert_candidate` and `active_reply_candidate` protect the fixed buffers.
- USB input is limited to read-only commands; BLE requires an authenticated session. The passkey trace exists only in the debug config.

### Storage (`firmware/src/history.c`)

- Fixed-size little-endian record with CRC, FCB partition, rotation on full. `last_id` increments before the flash write so a timed-out write cannot reuse an ID. Good.
- On rotation the walk resets `stored` but keeps `last_id`. Correct for monotonic IDs.
- `history_open` sets `boot_id = last_id + 1`, so each boot gets a distinct boot value. Good.
- A write error is counted in `storage_errors` but not shown on the screen; only the export shows it.

### Power, GNSS, display, BLE

- Battery sampling uses a low-priority thread with a switched divider and the documented 4.9 ratio. The 390 kOhm / 100 kOhm divider draws little, so the 10 ms settle is reasonable.
- GNSS uses the native `gnss-nmea-generic` driver and public callbacks. The fix age limit is 2.5 s. The Vext hog keeps the GNSS main rail on, as ADR-012/014 require.
- Display code redraws only changed rows. It clamps columns but assumes callers stay in bounds; current callers do.
- BLE console uses a bounded queue, session IDs and a 100 ms wake delay in the main loop. The pairing display blocks button input while a passkey is shown. Acceptable.

### Active radio (`firmware/src/active.c`)

- Every AES/HMAC call imports and destroys a PSA key per block. This is simple and safe, but uses more CPU than keeping a key. Fine for a ping every 20 s.
- The 32-bit random tag gives a small collision chance over many pings. Impact is low because the reply also requires the correct requester hash and MAC.

## Open risks (already tracked)

- Stage 7T: estimate error and spread against a known repeater are unverified on hardware.
- GNSS: sustained fix retention, paired USB/BLE export, and the idle lockup remain open.
- Tracker state is RAM-only; sleep or reboot clears samples and the estimate. This is documented but worth telling the operator in the field log.

## Not checked

- Firmware build, UF2 size, stack headroom, and main-loop timing.
- Any hardware behaviour or field accuracy.
