# Veloster N ESP32-S3 OBD Gauge

A DIY OBD gauge for a 2018 Hyundai Veloster N with a manual transmission. An ESP32-S3 drives a 3.5-inch ILI9488 display to show vehicle data.

## Interactive dashboard preview

[![Simulated gauge in third gear with yellow shift lights](docs/shift-guide-preview.png)](https://leewonseok-kr.github.io/veloster-n-esp32-gauge/)

[Play the driving or neutral demo](https://leewonseok-kr.github.io/veloster-n-esp32-gauge/) to see the shift lights on the 480 × 320 dashboard. Both modes use simulated vehicle data and run in your browser.

## Photos and video

![Gauge operating in the vehicle](media/gauge-driving.png)

[Watch or download the operation video (MP4)](media/gauge-operation.mp4)

The photo and video are the original files supplied by the owner. The photo shows the central gear indicator, RPM, vehicle speed, tire pressures and temperatures, and engine-related readings. The factory speedometer and the gauge show different speeds in this photo; this alone does not establish calibration accuracy. The video is included as supplied and has not undergone frame-by-frame validation. File hashes and the video duration are listed in the [media manifest](media/manifest.json).

## Hardware

- ESP32-S3 N16R8 development board
- 3.5-inch 480 × 320 SPI TFT with an ILI9488 controller
- Existing 3.3 V CAN transceiver module
- Vehicle 12 V supply through the existing 5 V BEC regulator
- OBD CAN: 11-bit identifiers at 500 kbit/s; standard engine response ID `0x7E8`
- Active diagnostic requests; this configuration differs from the earlier RX-only logger

## Displayed data

| Reading | Implementation and limitations |
|---|---|
| RPM and vehicle speed | Combined queries for standard OBD PIDs `0C` and `0D` |
| ACC | Accelerator pedal PID normalized from raw 38–213 to 0–100%; not throttle plate position |
| REL boost | `(MAP − BARO) / 100 + 0.60` bar, with MAP and BARO in kPa. The owner-selected display offset is not a verified match to the factory boost gauge |
| Coolant, intake temperature, ECU voltage | Supported ECU readings. ECU voltage is not an independent measurement at the battery terminals |
| Oil temperature | Reference reading derived from an observed extended diagnostic response |
| Tire pressures and temperatures | Reference readings from extended TPMS responses; wheel mapping, conversion, and sensor update latency have validation limits |
| Forward gear | Estimated from the RPM-to-speed ratio; not a confirmed gear position sensor reading |
| Neutral | `N EST` at zero speed with a recent recognized non-reverse response, or during qualifying coasting. First gear with the clutch down can look identical at a stop. |
| Reverse | Based on an observed diagnostic response candidate |
| Brake | ON/OFF reference indication, not hydraulic pressure in bar |

Continuous clutch position, brake pressure, and driving mode data are not presented as supported features. The tire size used for gear estimation is **235/35 R19**.

## Shift guide

The startup sweep and live dashboard share ten shift-light segments. The full gear cell flashes in sync with the lamps, including when the display reads `N EST`. The underline on the RPM scale marks the three color bands. Red diagonal stripes start at 6,900 RPM.

| Color | Segment thresholds (RPM) | Time on | Time off |
|---|---|---:|---:|
| White | 5,000 / 5,250 / 5,500 / 5,750 | 650 ms | 120 ms |
| Yellow | 6,000 / 6,250 / 6,500 / 6,700 | 480 ms | 120 ms |
| Red | 6,800 / 6,900 | 220 ms | 120 ms |

## Wiring

![Development-board wiring overview](docs/wiring.svg)

See the [wiring notes](docs/wiring.md) for connections and power conditions. This diagram covers the current development-board assembly, not the separate integrated PCB design.

## No-sleep release

[Download v2026.12.03-shift-guide](https://github.com/LeeWonseok-kr/veloster-n-esp32-gauge/releases/tag/v2026.12.03-shift-guide) · [Source and flashing instructions](firmware/README.md)

This release removes automatic sleep and ignition wake detection. CAN acquisition runs during a 6.6-second startup sweep. The display then switches to live data once the required fields are ready, with a 15-second upper bound for unavailable readings. See the firmware instructions for the exact readiness criteria. **Disconnect power when parked: this version does not save parking battery power.** Faults and STOP still halt requests without automatic retries.

## Verification and remaining validation

Host display tests cover all ten RPM thresholds, flash timing, the neutral estimate at zero speed and the startup-to-live transition. The ESP32-S3 build passed. The application flashed over USB on December 3, 2026 has SHA-256 `3c6fe8fe25e8348261bc9f52d0676b54ed280a3334bdf06f081a344318b6e362`. The supplied photo and video show an earlier firmware version. In-car visibility and timing for this revision still need to be checked.
