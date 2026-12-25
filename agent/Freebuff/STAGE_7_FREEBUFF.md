# Stage 7 Freebuff · proposed changes

Date: 2026-12-25. Source: [general review](REVIEW.md).
Status: items FB7-01 to FB7-10 accepted by the operator and applied on 2026-12-25.
Rule: this list tracks only issues found in the review. It does not close Stage 7 or start Stage 8.

## Issue tracker

| ID | Status | Area | Finding | Change made |
| --- | --- | --- | --- | --- |
| FB7-01 | Done | Repository | The three Stage 6.3 logs were committed in `previous project revision` as raw `script` captures. | Stripped ANSI sequences, prompts and local paths. Kept the console lines. |
| FB7-02 | Done (field check open) | Radio power | Active TX used a leftover `tx_power = -9` with no documented setting or console output. | Added Kconfig region preset, frequency and TX power. Startup and `data` now print `radio profile ...`. Added radio notes and field log fields. Output power is still unmeasured. |
| FB7-03 | Done | Docs | `README.md` still said Stage 6T was pending. | Updated the status text. |
| FB7-04 | Done | Docs | `REFERENCES.md` described an adapted NCS GNSS driver that ADR-014 replaced. | Corrected the text to the SDK driver. Kept the Zephyr licence copy for the linked SDK code. |
| FB7-05 | Done (partial) | Tests | Stage 7 host checks had no source in the repo. | Added `tests/host/run.sh` and `tests/host/test_tracker.c` for the tracker model and survey fix age. Active-frame and command host cases wait for the main split. |
| FB7-06 | Closed | Repository | `firmware/.DS_Store` is on disk but already ignored and not tracked. | No change needed. |
| FB7-07 | Done | Firmware | `track_samples` printed ring order instead of age order. | Prints oldest sample first. |
| FB7-08 | Done | Firmware | Storage write errors were counted but not shown on screen. | Packets page shows `E<count>` and the status header shows `ST` when errors occur. |
| FB7-09 | Plan set | Firmware | `main.c` is one 2,022-line file. | Added [main split pathway](MAIN_SPLIT_PLAN.md) for Stage 8. No code moved yet. |
| FB7-10 | Done | Docs | Tracker samples live in RAM only. | Added a note to the Stage 7T field log template and the localisation document. |
| FB7-11 | Open | Solver | Found while writing host tests: (a) samples exactly on a circle around the first sample have an exact inverted solution when reference RSSI and exponent are free; (b) on a 150×100 m rectangle route with target near one corner (−45, 30), −38 dBm, exponent 3.0, the fit returned a wrong position about 73 m away with residual 1.42 dB and spread 83.7 m, and still reported `solved`. | Add a route shape that is not a ring to the field guidance (done). Review the fit search and acceptance limits before trusting corner positions. Reproduce with the rectangle route in `tests/host/test_tracker.c`. |
| FB7-12 | Done | Tests | The first host-test run exposed the two limits above. | Tests now use a rectangle route. Host checks cover synthetic fit, different power and exponent, outlier, geometry, gates, ring pointer and fix age. |

## Radio power review

### Current state

- One modem config is used for RX and TX: 869.618 MHz, BW 62.5 kHz, SF8, CR 4/5, chip TX power −9 dBm, `tx = false`.
- The `−9` value came from `src/main.cpp`: `minimumOutputPowerDbm = -9`, commented as needed by the receive-only prototype. It was not chosen for active TX.
- `send_request()` uses the same config for `lora_send()`. CTX (P1.09) selects the FEM TX path around the send. PA_CSD (P0.12) is the `antenna-enable-gpios` line of the SX1262 node.
- The radio profile is now a build option and is printed at startup and in `data`.

### What the hardware allows

- Heltec lists the T096 maximum as 28 ±1 dBm. The SX1262 sits behind a KCT8103L FEM.
- The KCT8103L datasheet gives about 33 dB small-signal TX gain and 28 dBm saturated output at 3.3 V. The FEM is driven near or into gain compression at some SX1262 settings. Real output at −9 dBm is not known from source. Measure it or do not state a figure.
- 869.618 MHz sits in the 869.40–869.65 MHz sub-band. In the UK (Ofcom IR 2030) and the EU this allows 500 mW (27 dBm) e.r.p. with 10% duty cycle or less, or LBT/AFA. The native SX126x backend has no CAD, so the firmware relies on the duty-cycle limit.
- Duty cycle now: a 53-byte ping is 468 ms. At the 20 s tracker interval that is 2.3%. A 12-byte discover is 263 ms. The manual cooldown is 60 s and the tracker shares the same lock. All paths stay below 10% while the 20 s interval and the one-second airtime cap are kept.
- The band is not valid in the US, AU or other regions. The setting must match the operator's location.

### Risks

1. Output power and antenna gain are unmeasured. The 500 mW e.r.p. limit includes antenna gain.
2. The −9 dBm default is a leftover, not a measured choice.
3. The setting is build-time only. No tracker session can mix TX power values. Changing the build option stops the old tracking set because the device restarts.
4. The tracker fit estimates reference RSSI, so a TX power change between sessions is fine.

### Proposed follow-up

- FB7-02a: Done. Kconfig region preset and TX power with range checks. Default stays EU 869.618 MHz, −9 dBm.
- FB7-02b: Done. Startup and `data` print `radio profile`.
- FB7-02c: Done. Field log records the radio profile; the setting is build-time only.
- FB7-02d: Open. Measure TX output in Stage 7T if a power meter is available, or record that output is unverified.
- FB7-02e: Open. Do not raise TX power before checking the local rule and antenna gain.

### Not checked

- Actual TX output on the test unit.
- The local regulator for the operator's field site.

### Build

Built with the codex pipeline in `/private/tmp/mesh-finder-ncs-stage2`: sources staged to `firmware-stage7`, then `.venv315/bin/west build --no-sysbuild -b heltec_t096 -d build-stage7 firmware-stage7`. Flash 269,344 bytes, RAM 150,724 bytes. UF2 539,136 bytes at `0x26000–0x67cff`. Output: `build/stage-7/Mesh-Finder-T096-zephyr-stage7-freebuff.uf2`, SHA-256 `cc6d957b70e03e38f16cf99823450d86d7733a9cc7cc35039e91ff7cd5e43e1a`.
