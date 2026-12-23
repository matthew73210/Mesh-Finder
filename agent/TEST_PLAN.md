# Test plan

Stage 0 validates documentation and repository metadata. The tests below are planned for later approved stages. Record the commit, test conditions, results, and any failures. For hardware runs, record the board revision, firmware versions, and relevant radio settings.

| Category | Validation |
| --- | --- |
| Firmware compilation | Build the confirmed T096 target from a clean checkout and record the toolchain, dependencies, and output size. |
| GNSS acquisition | On T096 hardware, verify acquisition, timestamps, fix age and quality, and handling of fix loss and recovery. |
| Packet reception | Check packet metadata, RSSI, and SNR on hardware with a known MeshCore sender and matching radio settings. |
| Physical transmitter identification | Compare direct and forwarded packets in a controlled setup with known senders. Verify that insufficient evidence yields an ambiguous result. |
| Active discovery | Exercise verified discovery and targeted ping operations with standard MeshCore peers. Test absent responses, retry limits, and airtime accounting. |
| Measurement persistence | Check that observations survive restart, and exercise full storage and interrupted writes. |
| Synthetic localisation datasets | Generate known positions and exact or noisy observations. Measure position error against ground truth using predetermined tolerances. |
| Unknown transmitter power | Vary effective reference power while holding position and propagation exponent fixed and compare fitted values to ground truth. |
| Unknown propagation exponent | Vary the exponent and test joint estimation with unknown power under known measurement geometry. |
| Poor measurement geometry | Test collinear, clustered, and sparse samples for ambiguity or appropriately high uncertainty. |
| RSSI noise and outliers | Sweep noise and outlier levels in repeatable synthetic runs and measure position error and failure behaviour. |
| Localisation uncertainty | Compare reported uncertainty to empirical error over repeated synthetic datasets and field trials. |
| Physical field testing | Walk repeatable paths around nodes with known positions. Record environment, ground-truth accuracy, geometry, position error, and uncertainty. |
