# Project handoff

[AGENTS.md](../AGENTS.md) is the repository entry point for every agent. If your tool needs an explicit starting prompt, use the repository root as its working directory and ask it to read `AGENTS.md` before starting.

| Document | What belongs there |
| --- | --- |
| [PROJECT_STATE.md](PROJECT_STATE.md) | Current stage, latest verified build and hardware result, blockers and next action |
| [TODO.md](TODO.md) | Stage checklist, follow-ups and approval gates |
| [DEVELOPMENT_RULES.md](DEVELOPMENT_RULES.md) | Shared workflow, validation and source requirements |
| [PROJECT_BRIEF.md](PROJECT_BRIEF.md) | Product scope |
| [ARCHITECTURE.md](ARCHITECTURE.md) and [DECISIONS.md](DECISIONS.md) | Design, approved decisions and rationale |
| [REFERENCES.md](REFERENCES.md) | Pinned sources, dependencies and licences |
| [TEST_PLAN.md](TEST_PLAN.md) | Validation procedures |
| [ISSUE_TRACKER.md](ISSUE_TRACKER.md) | Stage 7 review and field issues |
| [Build records and field summaries](../docs/) | Evidence and reproducible procedures |
| [Agent profiles](profiles/README.md) | Optional tool setup and agent-specific notes |

When handing off work, record what changed, the revision or firmware version tested, the checks actually run, and the next action or blocker. Link to evidence from the shared records. Label host checks, firmware builds, and physical T096 results separately. Record the operator's approval when a stage advances.

Use repository-relative links and the pinned dependency versions. The [build procedure](../docs/stage-2-zephyr.md#build) uses a west workspace path without spaces. Run the host checks with `tests/host/run.sh` from the repository root.

Use the repository-root `results.md` for hardware test requests, observations and raw console output. Create it if it is missing. For each run, append the firmware version, requested checks, expected observations and results. Git ignores this file. Keep exact locations, routes, node identities and raw device exports out of tracked project records.
