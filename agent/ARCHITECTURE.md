# Architecture

## Selected firmware architecture

Mesh-Finder is a dedicated standalone application built with Zephyr and nRF Connect SDK on the Heltec T096. Use an application-owned west manifest and CMake project, a T096 board definition under the application board root, and small Devicetree and Kconfig configurations. Select and pin the NCS release during the approved foundation work. Keep drag-and-drop UF2 output as a build deliverable. The exact SDK and bootloader compatibility must be verified before an image is offered for flashing.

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

- Use the upstream MeshCore T096 target as hardware and interoperability evidence. Use the ZephCore board and native Zephyr APIs to establish the receive-only Mesh-Finder foundation in the selected NCS workspace.
- Bind RF metrics and receive time at packet ingress. Associate each observation with a GNSS fix and its age, and preserve unknown or ambiguous transmitter attribution.
- Use signed public adverts and documented zero-hop discovery as evidence. Reserve the targeted repeater clock/status exchange for Stage 5. Exclude forwarded observations with unresolved transmitter identity from position fitting.
- Validate the flash budget before choosing a storage backend. Keep the storage format, solver and display interaction design open.

See the [original Stage 1 analysis](../docs/stage-1-analysis.md) for the MeshCore source trace and the ZephCore evaluation below for the corrected foundation handoff.

## ZephCore evaluation

The pinned ZephCore revision already declares `heltec_t096` as a custom nRF52840 QIAA board, with companion and repeater release roles. The board definition covers SPI2 SX1262 and KCT8103L FEM, UART0 UC6580, SPI3 ST7735S, GPIO button and LED, battery ADC, power regulators, and USB CDC. External flash is disabled and the GNSS PPS signal is documented without a consumer. The board defconfig enables native UF2 output and the Devicetree code partition. Its S140 6.1.1 layout reserves `0x00000–0x25FFF`, places the application in `0x26000–0xCFFFF`, and reserves settings, LittleFS and UF2 bootloader regions above it. This establishes existing board support at source level. Physical compatibility remains to be verified on Mesh-Finder's unit. [Pinned board source and layout](REFERENCES.md#zephcore-snapshot)

### Architecture and build separation

ZephCore keeps the portable MeshCore packet and dispatcher code in `src/` and `include/mesh/`, adds role policy in `app/`, and implements board, radio, GNSS, clock, and transport interfaces in `adapters/`. CMake discovers custom boards through `BOARD_ROOT` and layers shared, SoC, board, role and application configuration. Board manifests drive the release matrix. Its CMake setup also applies patches and copies additional files into the west workspace at configure time. The ZephCore west manifest pins upstream Zephyr at `e642f1831c70a4596f5187e4c2b25f8e8e7cf5a4`. Mesh-Finder's NCS workspace will supply its own Zephyr and modules. Any needed ZephCore patch must be assessed against that exact SDK revision. [Build files and architecture references](REFERENCES.md#zephcore-snapshot)

### Component disposition

| Area | Source finding | Mesh-Finder disposition |
| --- | --- | --- |
| Board definition and UF2 | T096 pinctrl, regulators, flash partition, and UF2 configuration already exist. The board references shared partition/filesystem includes and several ZephCore-specific aliases and bindings. | Adapt the MIT board hardware descriptions, preserving file notices. Resolve board include and binding paths against NCS. Keep a minimal app configuration and verify the UF2 family, application start, size, and reserved regions. |
| SX1262 and external FEM | The board uses Zephyr's native SX126x backend. DIO1 signals RX, DIO2 switches the RF path, and DIO3 drives the 1.8 V TCXO. ZephCore adds the `lna-bypass-gpios` binding to control KCT8103L CTX. The radio adapter uses family extensions for quarter-dB SNR, gain, CAD and other controls. | Use the NCS Zephyr driver directly where its API and bindings suffice. Verify CSD, CTX, DIO2 and CRC behaviour against the chosen driver. Adopt or adapt only a needed FEM or packet-status extension with a tested NCS-compatible change. Leave the broader CAD and radio maintenance machinery outside the receive-only foundation. |
| Packet receive and metrics | `LoRaRadio` calls async reception, copies payload and metrics together into a bounded SPSC ring, and drops new packets on overflow. SX126x can supply quarter-dB SNR via the patched operation layer. The dispatcher parses bounds, version, route and path when dequeuing. Its public last-metric fields are also written by the RX callback. | Reuse the native LoRa API. Adapt the bounded handoff pattern so each application record owns its RSSI, SNR, time and bytes. Use SNR at the precision the chosen backend can provide. Preserve the CRC requirement and cover back-to-back reception and overflow with tests. Use the bounds checks as a parser reference without pulling in forwarding. |
| Discovery and active TX | The dispatcher and mesh process adverts and direct zero-hop control traffic. Repeater and sensor roles handle type-filtered discovery, tagged zero-hop replies, and rate limits. Companion implementations consume responses. The repeater also handles a direct clock/status probe. Active send paths combine packet queues, receive/busy checks, CAD/LBT policy and Zephyr LoRa TX. | Reference these protocol handlers and reuse narrow portable helpers only after checking dependencies and bounds. Attribute measurements to the physical transmitter using route and response evidence. Defer TX to the approved active stage, with explicit solicitation, reply matching, and region-specific airtime constraints. |
| GNSS | The UC6580 is a `gnss-nmea-generic` device at UART0 115200 baud. MCU RX is P0.23 and TX is P0.25. ZephCore's GNSS manager consumes Zephyr data callbacks and has separate rail/reset handling, fix policy, RTC updates and vendor-specific configuration. | Use the native GNSS driver, callback, and regulator/GPIO APIs directly. Adapt only the board power/reset handling and application fix snapshot. Timestamp each accepted fix, preserve native coordinate and quality units, and reject stale fixes for tagging. Verify startup and fix-loss semantics on the chosen SDK before adding any receiver commands or patches. |
| Display and controls | SPI3 MIPI-DBI drives a 160×80 ST7735S through Zephyr's `sitronix,st7735r` binding. The panel timing, orientation and power/backlight controls are board data. A MIT `zephcore,mono-tft` shim converts the companion's 1-bit CFB rows to RGB565. The stock button policy includes a transmit action. | Reuse the Zephyr display and GPIO input APIs and adapt the panel/power data. Use the mono wrapper only if the selected UI needs CFB. Build Mesh-Finder's own localisation UI and map the button to survey actions. |

ZephCore's receive-only Observer is an ESP32 Wi-Fi/MQTT role. Its receive-only control flow is a reference. Mesh-Finder keeps acquisition and display local and does not import the Observer service or the companion/repeater application. [Role and driver sources](REFERENCES.md#zephcore-snapshot)

### Foundation acceptance

The [Stage 2 Zephyr build](../docs/stage-2-zephyr.md) pins NCS v3.4.3 and uses its native SX126x backend. The receive-only application holds CTX low through a board GPIO hog and uses native UF2 generation. The [Stage 2T hardware checkpoint](../docs/stage-2-testing.md) verifies boot, radio startup and reception from the console capture before Stage 3 adds GNSS and measurement acquisition.

## Earlier prototype evidence

The earlier Stage 2 and Stage 3 records document the PlatformIO/Arduino prototype and its hardware and measurement findings. [Prototype build record](../docs/stage-2-build.md) · [Prototype acquisition record](../docs/stage-3-acquisition.md)

## Zephyr Stage 3 acquisition

A LoRa callback stores each packet's metrics and receive timestamp as one observation. The Zephyr GNSS callback publishes the current fix. The survey state attaches it to packets only while valid and within 2.5 seconds of publication. A bounded diagnostic queue feeds the console, and the last observation feeds the local ST7735S status screen. Hardware validation is the Stage 3T checkpoint. [Acquisition and screen notes](../docs/stage-3-zephyr.md)

## Zephyr Stage 4 discovery

A separate bounded queue takes candidate adverts from the LoRa callback. The main thread validates the public adverts with pinned Monocypher and updates a RAM table keyed by full public key. Screen entries show recently heard advertisers and observed route evidence. Packet metrics stay with each RF observation. [Discovery and screen notes](../docs/stage-4-discovery.md)

## Zephyr Stage 5 requests and sleep

Authenticated Bluetooth UART commands start bounded transactions from the main loop, which manages radio mode and the node table. The LoRa callback queues candidate replies and packet metrics. Discovery records unsigned full-key claims, and targeted clock requests use an ephemeral MeshCore identity with Monocypher and the SDK's PSA crypto provider. The app controls the T096 CTX GPIO around native SX1262 sends and resumes passive reception immediately afterward. Sleep disables the external rails and uses the Nordic System OFF state with GPIO wake. [Stage 5 protocol and radio behavior](../docs/stage-5-active.md#protocol-and-radio-behavior)

## Zephyr Stage 6 history

The LoRa callback queues each packet's observation and any candidate advert or active response together. The main loop classifies that evidence and writes a single checksummed record per observation to an application-owned FCB partition. A second application-owned FCB partition holds the 1 Hz diagnostic log (ADR-018). Bluetooth and read-only USB serial clients page by record ID. The GPS screens read the existing fix stream and a recent NMEA GSV satellite snapshot. The field UI draws directly to the ST7735 in RGB565. The repeater menu saves full keys for stable selection and confirms the target before sending. [Stage 6 field menu and storage](../docs/stage-6-history.md)

## Stage 6.3 UC6580 receiver support

The built-in UC6580 uses the pinned SDK’s `gnss-nmea-generic` driver. The app consumes Zephyr’s public navigation and satellite callbacks for tagging and display. The firmware leaves rate and constellation control to the receiver. Vext and the backlight stay on during GNSS acquisition. The tracker map fits direct GPS-tagged RSSI samples for the current target and withholds an estimate when geometry or fit quality is insufficient. [Stage 6.3 review](../docs/stage-6.3-gnss.md)

## Stage 7 on-device localisation

The tracker fits a local horizontal position, effective reference RSSI and a bounded path-loss exponent using GPS-tagged, request-matched direct replies from the selected repeater. It profiles the radio parameters with robust regression at each search point. The map and console consume the solution only with adequate measurement geometry and model support. [Model and limits](../docs/stage-7-localisation.md)

The radio region, frequency and chip TX power are Kconfig options. Startup and `data` report the firmware version and radio profile (ADR-016). The live tracker samples live in RAM and clear on sleep or reboot. A separate 320 KiB diagnostic FCB partition persists a 1 Hz GNSS and satellite snapshot plus tracker snapshots and start, stop and reply events for readback in `diag [after_id]` (ADR-018, ADR-019). Its first open erases stale non-FCB content from the old application area. Diagnostic records are padded to the nRF flash write alignment of 4 bytes, and `clean` erases both flash stores. No-Bluetooth builds keep the nRF entropy driver enabled for request tags and PSA crypto.

## Stage 8 preparation

`main.c` holds boot, radio, storage, console, export, tracker timing and UI in one file. The planned split moves these into modules without changing behaviour. The working plan is [the main split pathway](Freebuff/MAIN_SPLIT_PLAN.md); the work is tracked in [TODO.md](TODO.md) under Stage 8 and needs operator approval before it starts.
