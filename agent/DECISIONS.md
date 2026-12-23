# Architectural decisions

| ID | Date | Decision | Rationale | Supporting evidence | Consequences |
| --- | --- | --- | --- | --- | --- |
| ADR-001 | 2026-12-23 | Use the Heltec Mesh Node T096 as the standalone target. | The target integrates the radio, GNSS, and operator interface needed for a mobile survey. | [Project brief](PROJECT_BRIEF.md) and [Heltec T096 documentation](https://wiki.heltec.org/docs/devices/open-source-hardware/nrf52840-series/t096/) | Verify the board revision and peripheral interfaces before selecting implementation components. |
| ADR-002 | 2026-12-23 | Use the pinned MeshCore MIT licence text for the repository. | Preserve the upstream copyright and permission notice in preparation for possible code reuse. | [Pinned MeshCore licence](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/license.txt) | Review exact versions and retain applicable component notices when adding third-party code. |
| ADR-003 | 2026-12-23 | Defer implementation choices until upstream and hardware analysis. | Toolchain, hardware interfaces, protocol feasibility, and resource limits inform component selection. | [Development checklist](TODO.md) and [open architecture questions](ARCHITECTURE.md#open-questions) | Stage 0 contains documentation only. Stage 1 requires user approval. |
