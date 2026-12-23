# Architecture

## Requirements

- Run measurement collection, storage, localisation, and operator interaction on the T096 without network services.
- Pair packet-level RSSI and SNR with a timestamped receiver position and GNSS fix quality. Retain the timing and attribution evidence needed to determine which measurements are suitable for localisation.
- Distinguish physical transmitter identity from packet origin. Represent missing or ambiguous identity explicitly and exclude ambiguous observations from node-specific fitting.
- Keep passive collection available independently of active discovery. Active exchanges must use documented MeshCore behaviour and comply with the applicable RF limits.
- Persist repeated observations and recover them after restart. Support position estimation with unknown effective power and propagation exponent, including uncertainty and insufficient-data outcomes.
- Expose collection status, target selection, and localisation results through on-device controls and display.

## Open questions

- Which T096 revision is available for testing? Confirm board pin mappings, GNSS and display interfaces, radio front-end control, storage capacity, and upload method.
- Which public packet types and supported discovery exchanges provide enough evidence to identify the physical transmitter? How should the device handle forwarded traffic and ambiguous identifiers?
- How closely can RF timestamps and GNSS fixes be associated while the operator moves? Which fix quality and age limits make an observation usable?
- What power, airtime, and radio settings apply to the intended operating region?
- What are the storage endurance, capacity, and interrupted-write recovery requirements?
- Which measurement geometry and propagation assumptions support jointly estimating position, power, and path-loss exponent? How should uncertainty and outliers be handled?
- Which upstream components can be reused given the hardware, memory, and licence requirements?

Framework, drivers, libraries, storage format, and mathematical solver remain open until the relevant analysis is complete.
