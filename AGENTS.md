# Agent instructions

These instructions apply to every agent working in this repository. Before making changes, check the branch and working tree with `git status --short --branch`. Read [PROJECT_STATE.md](agent/PROJECT_STATE.md), [TODO.md](agent/TODO.md), and [DEVELOPMENT_RULES.md](agent/DEVELOPMENT_RULES.md). Use the [handoff guide](agent/README.md) to find and update the shared project records.

Read the relevant documents for the approved stage.

- [PROJECT_BRIEF.md](agent/PROJECT_BRIEF.md) for product scope.
- [ARCHITECTURE.md](agent/ARCHITECTURE.md) and [DECISIONS.md](agent/DECISIONS.md) for requirements, open questions, and prior decisions.
- [REFERENCES.md](agent/REFERENCES.md) for primary sources and dependency licensing.
- [TEST_PLAN.md](agent/TEST_PLAN.md) for validation.
- [ISSUE_TRACKER.md](agent/ISSUE_TRACKER.md) for review issue status.

Zephyr with nRF Connect SDK is the selected Mesh-Finder firmware architecture. Obtain user approval before changing it.

Consult the pinned [ZephCore reference](agent/REFERENCES.md#zephcore-snapshot) and [reuse assessment](agent/ARCHITECTURE.md#zephcore-evaluation) before designing or implementing firmware. Check the relevant board, Devicetree, Kconfig, drivers, and protocol source. Prefer compatible Zephyr-native components. Add a ZephCore dependency or copied code only where the assessment identifies a concrete need, and preserve the original notices for any reused code.

Work on one approved stage at a time. Validate changes, update the project state and checklist, and make a descriptive commit before closing a stage. Await user approval before starting the next stage.

On your first task in this repository, create an [agent profile](agent/profiles/README.md) if one does not already exist for your agent. A short README linking to the shared instructions is enough. Keep decisions, test results, open issues and the next action in the shared records so the next agent can work from the checkout.

Append each hardware test request to the repository-root `results.md` before handing it to the operator. Record the firmware version, requested checks and expected observations. The operator can append observations and raw console output to the same entry. Keep identifying details and raw captures in ignored local files. Record only redacted findings in tracked project documents.
