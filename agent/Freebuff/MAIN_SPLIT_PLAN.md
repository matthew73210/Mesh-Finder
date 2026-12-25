# Stage 8 · main.c split pathway

Status: working plan only. Tracked in [TODO.md](../TODO.md) and referenced by [ARCHITECTURE.md](../ARCHITECTURE.md). Do not start until Stage 7T is closed and the operator approves Stage 8.
Goal: reduce `firmware/src/main.c` (about 2,022 lines) in small, behaviour-preserving steps.
Every step must build and keep the existing console output, screen pages and host checks unchanged.

## Target layout

| File | Owns | Moves out of main.c |
| --- | --- | --- |
| `firmware/src/app_state.h` | Shared state structs (`survey_state`, `tracker`, `exchange`, `ui`, `storage_status`, flags). Declares one app context handle instead of file-scope globals. | Type and state definitions at the top of main.c. |
| `firmware/src/radio_service.c` | `send_request`, `finish_exchange`, `tx_cooldown_until`, `next_tx_allowed`, `service_tracker`, `start_tracker`, `stop_tracker`, active reply handling, radio receive path. | Exchange, tracker scheduling and active reply code. |
| `firmware/src/console_export.c` | `output_line`, `output_printf`, command parsing, `history`/`satellites`/`nodes`/`gps` print, `data` export state machine, firmware/radio profile lines. | Console and export code. |
| `firmware/src/field_ui.c` | Screen pages, `render_lines`, `show_*`, picker, hold prompt, battery header, status/GPS/tracker text. | Display and button UI code. |
| `firmware/src/app_tracker.c` | Tracker navigation glue, `tracker_navigation`, estimate current check, tracker console lines. | Tracker glue that calls `tracker_position.c`. |
| `firmware/src/main.c` | Boot order, device setup, main loop tick, calls into the modules. Target under 250 lines. | Only orchestration remains. |

Existing pure modules stay as they are: `survey.c`, `discovery.c`, `active.c`, `history.c`, `satellites.c`, `tracker_position.c`, `field_display.c`, `ble_console.c`, `board_power.c`, `command.c`.

## Step order

1. **Add firmware/radio profile and version lines** (implemented in firmware `v0.7.0`).
2. **Make state explicit.** Move state structs into `app_state.h` and pass a pointer to functions. No logic change.
3. **Move console/export.** Export is the largest self-contained block. Keep the same line formats and `data_end` counts.
4. **Move trader glue.** Keep the solver in `tracker_position.c`. Move navigation and console lines only.
5. **Move radio service.** Keep one owner for the exchange and tracker timers. Keep the same lock rules and cooldowns.
6. **Move field UI.** Keep the page enum, rotation order and hold prompt identical.
7. **Trim main.c.** Leave only boot, device checks, `ble_console`/`history` init, and the main loop.

## Rules per step

- One module per commit. Do not mix a move with a logic change.
- Keep lock ownership clear: `status_lock` protects `survey`; the main thread owns `tracker` and `exchange`.
- Move the related `static` helpers with the code, then remove them from `main.c` in the same change.
- After each step: build the T096 UF2, record flash/RAM size, run `tests/host/run.sh`, and confirm the startup and `data` lines are unchanged except the intended new fields.
- Update `agent/PROJECT_STATE.md` and `agent/TODO.md` only when the Stage 8 work is approved.
- Add host tests when code becomes separable: active-frame parsing in `active.c`, command parsing in `command.c`, history disk packing in `history.c`.

## Acceptance for the split

- `main.c` is under 250 lines and reads as boot order plus loop tick.
- No duplicate state: each variable has one owning module.
- Existing screen pages and console line names do not change.
- The built UF2 starts, receives, tracks and exports on the T096.
