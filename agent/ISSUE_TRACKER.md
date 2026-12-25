# Issue tracker

Source: [general review](Freebuff/REVIEW.md).
Rule: this page tracks only issues found in the Stage 7 review and field test.
Project state, decisions, build records and tests are kept in the main `agent/` documents.

| ID | Status | Finding | Action taken |
| --- | --- | --- | --- |
| FB7-01 | Done | Stage 6.3 logs held raw terminal escape codes, prompts and local paths. | Cleaned. |
| FB7-02 | Done (field check open) | Active TX used a leftover `tx_power = -9` with no documented setting or console output. | Kconfig region/frequency/TX power options and `radio profile` output added. See ADR-016. Output power is unmeasured. |
| FB7-03 | Done | `README.md` still said Stage 6T was pending. | Updated. |
| FB7-04 | Done | `REFERENCES.md` described an adapted GNSS driver replaced by ADR-014. | Corrected. |
| FB7-05 | Done (partial) | Stage 7 host checks had no source in the repo. | Added `tests/host/` for the tracker model and survey fix age. Active-frame and command cases wait for the main split. |
| FB7-06 | Closed | Ignored `firmware/.DS_Store` present on disk. | No action needed. |
| FB7-07 | Done | `track_samples` printed ring order. | Prints oldest first. |
| FB7-08 | Done | Storage write errors were not shown on screen. | Packets page shows `E<count>`; status header shows `ST`. |
| FB7-09 | Plan set | `main.c` is one 2,022-line file. | [Main split plan](Freebuff/MAIN_SPLIT_PLAN.md) written and linked from `TODO.md`. |
| FB7-10 | Done | Tracker samples sit in RAM only. | Noted in the field log template and localisation document. |
| FB7-11 | Open | Solver limits found in host tests: ring routes give an inverted solution; a target near a walked-area corner can get a wrong `solved` fit. | Route guidance added. Solver review tracked in `TODO.md`. |
| FB7-12 | Done | Host-test route shape. | Tests use a rectangle route and pass. |
| FB7-13 | Open | Tracker pings were not shown on the Tracker or Track map screen. | Recent ping events now show on both screens. Build `v0.7.1` needs field check. |
| FB7-14 | Open (field check) | Field report: tracker ping interval seen as 60 s. | Code uses 20 s and the field log shows 20 s gaps. Screen now shows ping events and countdown. Check on hardware. |
| FB7-15 | Open | Field report: estimated distance did not show. | The USB export starts on a later boot before tracker start, so it has no `track_` rows. Tracking was active in the last test, but tracker samples are in RAM only and were lost at reboot. Many tagged replies had HDOP above 4 and the tracked route had poor geometry. Send `data` while tracking is active, and collect at least 8 accepted points on a two-sided route. |
| FB7-16 | Open | Field report: COG missing on screen and fix lost after about 300 s. | Stage 7 did not change GNSS or COG code. The log shows listed satellites with no measured C/N0. The operator now reports fast, solid locks on the same unit with ZephCore/MeshCore and Meshtastic. Schematic/source review ruled out firmware-controlled GNSS RF power or LNA enable, missing CFGSYS, DC/DC, UART pins and LoRa FEM state. Remaining Mesh-Finder differences: SW-split BLE controller with permanent 100–150 ms advertising, continuous full-brightness display, continuous LoRa RX, and a 10 ms reset release. Bluetooth is now an off-by-default build option (`CONFIG_MESH_FINDER_BLE`) with a GNSS warning; the `v0.7.2` no-Bluetooth UF2 is ready for a T096 GNSS retest. Reference review found that ZephCore turns its display and backlight off after 10 s, while Mesh-Finder keeps the backlight on; screen auto-off is the next test candidate. UC6580 CWOUT interference reporting is available as an optional diagnostic. [Follow-up](../docs/stage-6.3-gnss.md#possible-issues-and-remedies-after-reference-review) |
| FB7-17 | Open | HDOP limit of 4 drops many field replies. | Checked against field log: 3 of 8 tagged pings on boot 83 exceeded HDOP 4. Solver also reported poor geometry for that route. |

Firmware version output (`firmware version=0.7.0`) and the radio profile lines are recorded in [DECISIONS.md](DECISIONS.md#adr-016), [PROJECT_STATE.md](PROJECT_STATE.md), and the Stage 7 verification section in [stage-7-localisation.md](../docs/stage-7-localisation.md).
