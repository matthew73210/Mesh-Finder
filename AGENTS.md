# Agent instructions

Before making changes, read [PROJECT_STATE.md](agent/PROJECT_STATE.md), [TODO.md](agent/TODO.md), and [DEVELOPMENT_RULES.md](agent/DEVELOPMENT_RULES.md). Read the relevant documents in `agent/` for the approved stage:

- [PROJECT_BRIEF.md](agent/PROJECT_BRIEF.md) for product scope.
- [ARCHITECTURE.md](agent/ARCHITECTURE.md) and [DECISIONS.md](agent/DECISIONS.md) for requirements, open questions, and prior decisions.
- [REFERENCES.md](agent/REFERENCES.md) for primary sources and dependency licensing.
- [TEST_PLAN.md](agent/TEST_PLAN.md) for validation.
- [ISSUE_TRACKER.md](agent/ISSUE_TRACKER.md) for review issue status.

Zephyr with nRF Connect SDK is the selected Mesh-Finder firmware architecture. Obtain user approval before changing it.

Consult the pinned [ZephCore reference](agent/REFERENCES.md#zephcore-snapshot) and [reuse assessment](agent/ARCHITECTURE.md#zephcore-evaluation) before designing or implementing firmware. Check the relevant board, Devicetree, Kconfig, drivers, and protocol source. Prefer compatible Zephyr-native components. Add a ZephCore dependency or copied code only where the assessment identifies a concrete need, and preserve the original notices for any reused code.

Work on one approved stage at a time. Validate changes, update the project state and checklist, and make a descriptive commit before closing a stage. Await user approval before starting the next stage.
