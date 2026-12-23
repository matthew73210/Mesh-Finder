# Project state

| Item | Verified state |
| --- | --- |
| Completed stages | Stage 0, repository and agent initialisation |
| Current stage | Stage 0 closed. Stage 1 awaits user approval. |
| Build status | No firmware build target exists. |
| Test status | Stage 0 checks cover the required files, upstream licence bytes, documentation consistency, ignore rules, and Git metadata. Firmware, simulated localisation, and physical hardware tests are pending implementation. |
| Known issues | Physical transmitter attribution, supported active exchanges, T096 board revision and interfaces, and final dependency obligations require Stage 1 analysis. |
| Last validated commit | Stage 0 documentation commit. Run `git log -1 --format=%H -- agent/PROJECT_STATE.md` to resolve its SHA-256 ID. |
| Validated Git baseline | `previous project revision` on `main`, matched by `origin/main` before Stage 0 changes. |
| Next action | Wait for approval to begin upstream MeshCore and T096 hardware analysis. |

Repository object format is SHA-256. The inspected MeshCore revision is recorded in [REFERENCES.md](REFERENCES.md).
