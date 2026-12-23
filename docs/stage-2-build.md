# Stage 2 · T096 firmware foundation

Both targets compiled on macOS arm64 with PlatformIO Core 6.2.0, Nordic nRF52 platform 10.11.0, Arm GNU Toolchain 14.2.1, CMSIS 5.7.0, and the MeshCore Adafruit nRF52 core fork at `d541301665b40959682252911e57b11df3ee651a`. Both build configurations specify S140 6.1.1 and link the application at flash address `0x26000`, with RAM starting at `0x20006000`. The core package supplies the S140 6.1.1 headers. [Core package](https://github.com/meshcore-dev/Adafruit_nRF52_Arduino/tree/d541301665b40959682252911e57b11df3ee651a)

| Target | Flash used / budget | Static RAM used / budget | Application flash limit |
| --- | ---: | ---: | ---: |
| MeshCore `Heltec_t096_companion_radio_usb` | 461,956 / 712,704 bytes | 101,380 / 235,520 bytes | `0xD4000` exclusive |
| Mesh-Finder `mesh_finder_t096` | 86,896 / 815,104 bytes | 9,812 / 235,520 bytes | `0xED000` exclusive |

## Reproduce the builds

Build the upstream reference in a separate checkout. The reference source was built as published at this commit. Its dependency ranges are those declared by upstream.

```sh
git clone https://github.com/meshcore-dev/MeshCore.git MeshCore-reference
cd MeshCore-reference
git checkout --detach 0ec908371c9e3e6c9244edff323990cfcf794a88
pio run -e Heltec_t096_companion_radio_usb
```

From Mesh-Finder's root:

```sh
pio run -e mesh_finder_t096
```

The standalone build writes `firmware.elf`, `firmware.hex` and `firmware.zip` to `.pio/build/mesh_finder_t096/`. The standalone application uses the upstream standard T096 linker layout. The upstream USB reference uses the companion layout with an additional internal filesystem reservation. See [Stage 1](stage-1-analysis.md#board-and-build-foundation) for board, storage and bootloader details.

## Receive-only behaviour

The application keeps the radio front end shut down during configuration and selects its RX/LNA path on success. It enters single-packet receive mode, drains each completed frame, checks CRC, and re-arms without printing or retaining payloads. Setup and the receive loop contain no transmit path. If initialisation or re-arming fails, the front end stays shut down until reset and the diagnostic status preserves the driver error code.

The default listen settings match the pinned upstream defaults at 869.618 MHz, 62.5 kHz bandwidth, SF8 and CR 4/5. To receive a peer on a different profile, set its parameters in [platformio.ini](../platformio.ini) and rebuild. The application uses the upstream TCXO voltage, DIO2 RF switch and boosted RX setting through RadioLib's public API. The upstream custom RX register patch was left out of the foundation. Its effect on the physical board remains to be evaluated during receive validation.

USB CDC reports the radio status and accepted and rejected LoRa frame counts every five seconds when a host is connected and there is room in the transmit buffer. A zero status indicates successful receiver arming. Frame counts indicate PHY activity and can include other LoRa traffic using the same parameters.

## Validation

- Built both targets successfully and checked their ELF load addresses.
- Reviewed the standalone application object calls and RadioLib receive path for TX scheduling. The application links no MeshCore dispatcher or Bluefruit stack.
- Ran a temporary host mock against the standalone source for success and failure at boot, idle polling, frame acceptance and rejection, receiver re-arming, shutdown after re-arm failure, and USB backpressure. These checks cover application control flow.
- The standalone build emits a RadioLib USB CDC advisory and bare-metal C library syscall-stub warnings. The physical board was not flashed. USB and RF operation on the T096, packet timing, and RX gain behaviour remain unverified on hardware.

## Source and notices

The copied board definition, pin variant, and linker script come from the same pinned upstream snapshot. The board definition points to the local variant directory. The variant's existing Seeed MIT notice is retained. The standalone build uses RadioLib 7.8.1 and the Arduino core's SPI and TinyUSB libraries. See [REFERENCES.md](../agent/REFERENCES.md#third-party-licence-considerations) for redistribution terms and the exact source links.
