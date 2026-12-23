# Architecture

## Requirements

- Run measurement collection, storage, localisation, and operator interaction on the T096 without network services.
- Pair packet-level RSSI and SNR with a timestamped receiver position and GNSS fix quality. Retain the timing and attribution evidence needed to determine which measurements are suitable for localisation.
- Distinguish physical transmitter identity from packet origin. Represent missing or ambiguous identity explicitly and exclude ambiguous observations from node-specific fitting.
- Keep passive collection available independently of active discovery. Active exchanges must use documented MeshCore behaviour and comply with the applicable RF limits.
- Persist repeated observations and recover them after restart. Support position estimation with unknown effective power and propagation exponent, including uncertainty and insufficient-data outcomes.
- Expose collection status, target selection, and localisation results through on-device controls and display.

## Open questions

- Which T096 revision, radio band variant, and bootloader are available for testing? Confirm the documented pin map, interface behaviour, and usable flash on the physical unit.
- How well do public adverts and supported zero-hop discovery and repeater exchanges establish transmitter identity across actual peer firmware versions?
- How closely can RF timestamps and GNSS fixes be associated while the operator moves? Which fix quality and age limits make an observation usable?
- What power, airtime, and radio settings apply to the intended operating region?
- What are the storage endurance, capacity, and interrupted-write recovery requirements?
- Which measurement geometry and propagation assumptions support jointly estimating position, power, and path-loss exponent? How should uncertainty and outliers be handled?
- Which upstream components are needed by the minimal receive-only build, and which dependency versions and licence obligations apply to that build?

## Stage 1 conclusions

- Use the upstream PlatformIO/Arduino nRF52 T096 target as the Stage 2 hardware and build baseline. Treat the first Mesh-Finder target as a standalone receive-only application.
- Bind RF metrics and receive time at packet ingress. Associate each observation with a GNSS fix and its age, and preserve unknown or ambiguous transmitter attribution.
- Use signed public adverts and documented zero-hop discovery as evidence. Reserve the targeted repeater clock/status exchange for Stage 5. Exclude forwarded observations with unresolved transmitter identity from position fitting.
- Validate the flash budget before choosing a storage backend. Keep the storage format, solver and display interaction design open.

See the [Stage 1 analysis](../docs/stage-1-analysis.md) for the source trace and Stage 2 handoff.

## Stage 2 foundation

The standalone target depends on the T096 board configuration, Arduino core, TinyUSB CDC and RadioLib. It processes receive events in a single loop, rearms the radio after each frame, and reports aggregate PHY counts over USB. Stage 3 can capture the receive timestamp, RSSI and SNR for the completed frame before re-arming, then associate a GNSS fix. See the [Stage 2 build record](../docs/stage-2-build.md).

## Stage 3 acquisition

The receive loop captures RF metrics before re-arming and associates the latest eligible GGA fix. A single bounded parser handles GNSS UART input. The latest observation is held in RAM with an explicit optional fix. The 2.5-second age limit is provisional until physical timing is measured. See the [Stage 3 acquisition record](../docs/stage-3-acquisition.md).
