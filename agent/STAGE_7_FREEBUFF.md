# Stage 7 Freebuff · issue tracker

Source: [general review](Freebuff/REVIEW.md).
Rule: this page tracks only issues found by Freebuff in the Stage 7 review.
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

Firmware version output (`firmware version=0.7.0`) and the radio profile lines are recorded in [DECISIONS.md](DECISIONS.md#adr-016), [PROJECT_STATE.md](PROJECT_STATE.md), and the Stage 7 verification section in [stage-7-localisation.md](../docs/stage-7-localisation.md).
