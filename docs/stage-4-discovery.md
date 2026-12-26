# Stage 4 · Passive MeshCore discovery

Mesh-Finder listens for public MeshCore v1 advertisements on the existing LoRa receive profile. It validates packet and advert bounds, decodes the role and display name, and verifies the advert signature using Monocypher 4.0.3, the same library version used by the pinned ZephCore reference. Verification runs in the main thread. The radio callback copies only candidate adverts into a separate eight-entry queue. Other LoRa frames still produce Stage 3 RF observations and are discarded after metadata collection. [Pinned MeshCore packet format](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/packet_format.md) · [Pinned advert payload](https://github.com/meshcore-dev/MeshCore/blob/0ec908371c9e3e6c9244edff323990cfcf794a88/docs/payloads.md#node-advertisement) · [Pinned ZephCore verifier usage](https://github.com/liquidraver/ZephCore/blob/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore/src/Identity.cpp) · [Monocypher licence](../firmware/licenses/Monocypher-LICENCE.md)

The table retains up to 24 nodes in RAM, deduplicates by the full 32-byte public key, and evicts the least recently heard entry when full. An older signed advert can refresh route evidence without replacing newer name or role metadata. The Nodes page shows up to four recently heard entries. Unnamed nodes use a short key label, and names are shortened and mapped to printable ASCII for the screen. Press USER to switch between Nodes and the RF/GNSS status page.

The route marker reflects the received advert. `0` means the frame carried zero hops, `R` indicates a flood with relay hops, and `?` indicates a direct route with remaining path entries. The signature authenticates the advertiser and signed payload. It does not authenticate the observed path or establish which radio transmitted the frame. The node table holds no RSSI/SNR. Those metrics remain with the RF observation, and `advert packet=` identifies the corresponding `packet=` line.

The console reports accepted adverts and whether each was new to the table. The periodic status adds the table size, candidate queue drops, and rejected advert counts. It contains no decoded messages, advert coordinates, or reconstructed routes.

## Build and verification

Built for `heltec_t096` with the pinned nRF Connect SDK v3.4.3 workspace. The UF2 uses the existing application partition at `0x26000`. Follow the [NCS build instructions](stage-2-zephyr.md#build) with a fresh build directory to reproduce it. Monocypher is fetched through [west.yml](../west.yml). The user button uses the Zephyr GPIO key driver and the P1.10 active-low mapping from the [pinned ZephCore board](https://github.com/liquidraver/ZephCore/blob/e6da09fa619fb4dcc12b84a7ca6d89b840e9c42d/zephcore/boards/nrf52840/heltec_t096/heltec_t096_nrf52840.dts).

Host tests with AddressSanitizer and UndefinedBehaviorSanitizer covered signed adverts, altered signatures, truncation, optional fields, version and path bounds, relay classification, full-key deduplication, eviction, and metadata ordering.

The build used 97,376 bytes of flash and 34,428 bytes of RAM. The 195,072-byte UF2 contains 381 blocks for the nRF52840. The blocks match the application HEX and write to `0x26000–0x3dcff`, within the existing application partition. The UF2 SHA-256 is `826cca8adc116d4612c6db299553147762263c223d5587391a5fcd0cb7a89d5a`.

## Stage 4T results

BLE connection, iPhone UART streaming, battery-powered operation, and LoRa reception passed. The iPhone received 5,659 bytes, and the console reported zero drops. The capture did not specify the UF2 filename.

| Packet | Bytes | RSSI | SNR |
| --- | ---: | ---: | ---: |
| 1 | 22 | −23 dBm | +11 dB |
| 2 | 22 | −45 dBm | +7 dB |

**Passive discovery passed.** The amended hardware capture recorded seven LoRa packets and five accepted MeshCore adverts. The adverts produced two unique nodes, a repeater (role 2) and a client (role 1). Repeated adverts left the node count steady. Advert decoding, name extraction, the status and Nodes screens, and BLE UART streaming passed. The run reported zero console drops, advert drops, and rejected adverts.

The GNSS run reported continuous updates, zero satellites, and no fix after 10 minutes outdoors under clear skies. Stage 3 previously reported up to 12 satellites. Position tagging could not be validated in the amended run. Detailed investigation is deferred. · [GNSS follow-up](../agent/TODO.md#deferred-gnss-regression)

## Hardware test

1. Use the Stage 4 firmware and record the UF2 filename in the capture. Use the iPhone Bluetooth console or USB serial at **115200 baud**. [iPhone connection instructions](stage-4-bluetooth.md)
2. On the Nodes page, note the initial count. Transmit an advert from a known MeshCore node on **869.618 MHz, 62.5 kHz bandwidth, SF8, CR 4/5, private sync word**. Verify that the name appears and the console shows a corresponding `advert packet=` line. Send another advert from the same key and check that the node count stays the same.
3. Press USER to switch to the RF/GNSS page and back. If a relay is available, capture a forwarded advert and check for the `R` marker and `path=flood-relay`.
4. Paste the relevant console lines and screen observations into [local results.md](../results.md). Note the sender and when you sent each advert.
