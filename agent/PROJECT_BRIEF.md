# Project brief

Build standalone firmware for the Heltec Mesh Node T096 that enables field localisation of MeshCore radio nodes using its GNSS, LoRa radio, display, and controls. The application must operate without an internet connection.

- Receive MeshCore packets passively. Support active discovery and targeted pinging where standard MeshCore nodes support them.
- Identify the physical transmitter of each usable observation. Preserve ambiguity when a packet may have been forwarded or attribution evidence is insufficient.
- Record GNSS-tagged RSSI and SNR measurements repeatedly as the operator moves. Store measurements persistently on the device.
- Evaluate relative RSSI, trigonometry, trilateration and multilateration, and nonlinear least squares for position estimation.
- Estimate unknown effective transmitter power and propagation exponent when observations support those estimates. Estimate localisation uncertainty and expose insufficient evidence to the operator.
- Provide on-device controls for collecting observations and viewing results.

Private message decoding and unnecessary route reconstruction are outside the project scope.
