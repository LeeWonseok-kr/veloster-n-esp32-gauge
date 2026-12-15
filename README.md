# Veloster N ESP32-S3 OBD Gauge

A DIY OBD gauge for a 2018 Hyundai Veloster N with a manual transmission. An ESP32-S3 drives a 3.5-inch ILI9488 display to show vehicle data.

## Interactive dashboard preview

[Open the thermal HUD demo](https://leewonseok-kr.github.io/veloster-n-esp32-gauge/) and choose a full drive, startup sweep, warm-up, tire temperatures, shift lights, intake temperature or thermal recovery. The browser uses simulated readings and accelerated timing. [Earlier driving and neutral demos](https://leewonseok-kr.github.io/veloster-n-esp32-gauge/shift-guide.html) remain available.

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
| REL boost | `(MAP − BARO) / 100` bar using kPa. Both the number and bar show signed gauge pressure without an added offset |
| Coolant, intake temperature, ECU voltage | Supported ECU readings. ECU voltage is not an independent measurement at the battery terminals |
| Oil temperature | Reference reading derived from an observed extended diagnostic response |
| Tire pressures and temperatures | Reference readings from extended TPMS responses; wheel mapping, conversion, and sensor update latency have validation limits |
| Forward gear | Estimated from the RPM-to-speed ratio; not a confirmed gear position sensor reading |
| Neutral | `N EST` at zero speed with a recent recognized non-reverse response, or during qualifying coasting. First gear with the clutch down can look identical at a stop. |
| Reverse | Based on an observed diagnostic response candidate |
| Brake | ON/OFF reference indication, not hydraulic pressure in bar |

Continuous clutch position, brake pressure, and driving mode data are not presented as supported features. The tire size used for gear estimation is **235/35 R19**.

## Thermal HUD

- A yellow pointer marks the oil-dependent warm-up band. Above the pointer the gear window shows **RPM CAUTION** with downward arrows. The warning clears 100 RPM below entry.
- Fresh oil temperature crossing 85°C ends warm-up. A two-second message precedes the normal display. White marks hold RPM and relative pressure peaks for three seconds, then return over half a second.
- High oil or coolant readings turn the affected cells red and take priority over shift lamps. High intake temperature only highlights the ITK cell. Tire pressure backgrounds change with reported TPMS temperatures.
- These are experimental display thresholds. The gauge does not command the engine or transmission. See the [thresholds and validation notes](firmware/README.md) for details.

## Shift guide

Startup tests the ten segments in sequence. The table describes normal live operation after warm-up. The full gear cell flashes in sync with the lamps, including when the display reads `N EST`. The underline on the RPM scale marks the three color bands. Red diagonal stripes start at 6,900 RPM.

| Color | Segment thresholds (RPM) | Time on | Time off |
|---|---|---:|---:|
| White | 5,000 / 5,250 / 5,500 / 5,750 | 650 ms | 120 ms |
| Yellow | 6,000 / 6,250 / 6,500 / 6,700 | 480 ms | 120 ms |
| Red | 6,800 / 6,900 | 220 ms | 120 ms |

## Wiring

![Development-board wiring overview](docs/wiring.svg)

See the [wiring notes](docs/wiring.md) for connections and power conditions. This diagram covers the current development-board assembly, not the separate integrated PCB design.

## Firmware

[Download the thermal HUD preview](https://github.com/LeeWonseok-kr/veloster-n-esp32-gauge/releases/tag/v2026.12.16-thermal) · [Build and flashing notes](firmware/README.md) · [Previous USB-tested version](https://github.com/LeeWonseok-kr/veloster-n-esp32-gauge/releases/tag/v2026.12.03-shift-guide)

**No automatic sleep. Disconnect power when parked.** CAN acquisition runs during the 6.6-second sweep. Live data replaces the demo when required signals arrive or after a 15-second timeout. Unavailable readings show `--`. Faults and STOP halt requests without automatic retries.

## Verification

This preview passed host tests and an ESP32-S3 build. It has not been flashed or evaluated on the vehicle. The photos and video show an earlier version. Confirm display legibility, response time and sensor interpretation on the intended hardware.
