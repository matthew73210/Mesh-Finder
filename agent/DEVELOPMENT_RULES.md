# Development rules

- Read [AGENTS.md](../AGENTS.md), [PROJECT_STATE.md](PROJECT_STATE.md), and [TODO.md](TODO.md) before starting work. Read the other agent documents relevant to the approved stage.
- Verify hardware capabilities against manufacturer documentation and upstream source. Verify protocol commands, hardware interfaces, libraries, and APIs at their sources. Distinguish verified facts from unresolved assumptions.
- Reuse upstream MeshCore components where appropriate. Preserve applicable licences, copyright notices, and attribution. Record exact versions and check source and binary distribution obligations for reused dependencies and drivers.
- Maintain interoperability with standard MeshCore nodes. Respect applicable RF transmission and airtime restrictions.
- Stay within the approved scope and work on one development stage at a time.
- Compile and test every implemented stage. Report only checks actually performed and distinguish simulated tests from tests performed on physical hardware.
- Update the project state and development checklist before completing a stage. Create a descriptive Git commit after validation.
- Obtain explicit approval before force-pushing, rewriting history, or deleting user files.
- Obtain user approval before proceeding to the next development stage.
