# References

## MeshCore snapshot

- Official repository: [meshcore-dev/MeshCore](https://github.com/meshcore-dev/MeshCore)
- Inspected branch: `main`
- Inspected commit: [0ec908371c9e3e6c9244edff323990cfcf794a88](https://github.com/meshcore-dev/MeshCore/commit/0ec908371c9e3e6c9244edff323990cfcf794a88)
- Repository licence: MIT, copyright © 2025 Scott Powell / rippleradios.com. Include the copyright and permission notice in redistributed copies or substantial portions. The root [LICENSE](../LICENSE) is byte-for-byte identical to the pinned [upstream licence](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/license.txt).
- Over-the-air protocol: [packet format](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/packet_format.md) and [payload definitions](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/payloads.md).
- Host-to-device interface: [MeshCore companion protocol](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/companion_protocol.md).
- Upstream build declarations: [T096 variant](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/variants/heltec_t096/platformio.ini) and [shared configuration](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/platformio.ini).

## Hardware

- Heltec identifies the nRF52840 MCU, SX1262 with a board-level power amplifier, and UC6580 GNSS receiver. Match the physical test unit to the documented revision before flashing. [Heltec T096 documentation](https://wiki.heltec.org/docs/devices/open-source-hardware/nrf52840-series/t096/)
- Manufacturer drawings and electrical documentation used to cross-check the upstream pin map. [Heltec V0.2 schematic](https://resource.heltec.cn/download/Mesh_Node_T096/Schematic/Mesh_Node_T096_V0.2.pdf) · [T096 datasheet](https://resource.heltec.cn/download/Mesh_Node_T096/Datasheet/Mesh%20Node%20T096.pdf)
- MCU peripherals and electrical specifications. [Nordic nRF52840 Product Specification](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/keyfeatures_html5.html?contentId=lQyrwMZHlFE5yAQpDbfoWQ)
- LoRa transceiver documentation and datasheet links. [Semtech SX1262](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262)
- GNSS receiver interfaces and electrical specifications. [Unicore UC6580 datasheet](https://en.unicore.com/uploads/file/uc6580-datasheet-en-r1-1.pdf)
- UC6580 GGA fields and position quality codes. [Unicore UFirebird II protocol specification](https://en.unicore.com/uploads/file/UFirebirdII%20Series%20Protocol%20Specification_EN_R1.5.pdf#page=18)

## Localisation and propagation research

- Differential RSS for source localisation with unknown transmit power. [Accurate and simple source localization using differential received signal strength](https://www.sciencedirect.com/science/article/pii/S1051200413000067)
- RSS localisation under uncertain path loss and unknown transmit power. [RSS-Based Method for Sensor Localization with Unknown Transmit Power and Uncertainty in Path Loss Exponent](https://www.mdpi.com/1424-8220/16/9/1452)
- Weighted least squares and log-normal shadowing for RSS localisation. [Weighted Least Squares Techniques for Improved Received Signal Strength Based Localization](https://www.mdpi.com/1424-8220/11/9/8569)

## Third-party licence considerations

Stage 2 uses the pinned board definition, pin variant, and linker script from MeshCore. The pin variant retains the Seeed MIT notice. The standalone build links RadioLib 7.8.1 and the pinned Arduino core's SPI and TinyUSB libraries. Other components below are upstream references or candidates for later stages. [Upstream T096 board definition](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/boards/heltec_t096.json) · [Upstream pin variant](https://github.com/meshcore-dev/MeshCore/tree/0ec908371c9e3e6c9244edff323990cfcf794a88/variants/heltec_t096) · [Upstream linker script](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/boards/nrf52840_s140_v6.ld)

| Component | Terms and follow-up for reuse |
| --- | --- |
| RadioLib 7.8.1, including the SX126x radio driver | MIT. Retain its own copyright and permission notice with copies or substantial portions. [Tagged licence](https://github.com/jgromes/RadioLib/blob/7.8.1/license.txt) |
| MicroNMEA, GNSS parser | Upstream declares LGPL-2.1. Verify the exact selected version, preserve notices, and plan for library source and relinking obligations if distributing a statically linked binary. [MicroNMEA licence](https://github.com/stevemarple/MicroNMEA#license) |
| TFT_eSPI, display driver | Its licence records the Adafruit MIT origin and FreeBSD terms for original code. Check the selected release and included fonts or assets. Retain applicable source notices and reproduce the required notices and disclaimers with binaries. [TFT_eSPI licence](https://github.com/Bodmer/TFT_eSPI/blob/master/license.txt) |
| Adafruit nRF52 Arduino core, MeshCore fork | The pinned core licence states LGPL-2.1-or-later. Review redistribution and relinking for linked core code, bundled libraries, startup code, and bootloader terms independently. [Pinned core licence](https://github.com/meshcore-dev/Adafruit_nRF52_Arduino/blob/d541301665b40959682252911e57b11df3ee651a/LICENSE) |
| Adafruit TinyUSB Arduino 3.7.0 | The selected submodule carries the MIT licence. Retain its licence and applicable notices for included components. [Pinned TinyUSB licence](https://github.com/adafruit/Adafruit_TinyUSB_Arduino/blob/7b30ff9e144c1364fcf5db0a491d5dbd3a3660ce/LICENSE) |
| Nordic SoftDevice headers and any selected vendor binaries | Bundled headers carry Nordic-only use, notice retention, no-endorsement, and binary restrictions. Check the exact SoftDevice package and its binary terms before redistributing firmware that includes it. [Bundled Nordic notice](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/lib/nrf52/include/ble.h) |
| CustomLFS 0.2.3 and filesystem layers | The inspected tag has no root licence file. Verify per-file grants and permissions for the wrapper and underlying filesystem code before reuse. [CustomLFS tag](https://github.com/oltaco/CustomLFS/tree/0.2.3) |
| Bundled Ed25519 implementation | The component notice requires preserving the notice in source distributions, identifying altered source, and accurately representing origin. [Bundled notice](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/lib/ed25519/license.txt) |

For the eventual build, inventory exact versions of inherited board support, SPI and Wire components, RTC and sensor libraries, crypto and telemetry libraries, toolchain runtime, and any dependencies specific to the chosen upstream example. Check source and binary obligations for both direct and transitive dependencies. Review any copied vendor driver, SDK, schematic, font, or asset under its own terms.
