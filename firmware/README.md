# No-sleep startup ceremony firmware

Release: `v2026.12.16-thermal` / STATUS build `20261216_thermal`.
Target: existing ESP32-S3 N16R8 development board and ILI9488 display. **Not the custom PCB.**

This version removes the automatic sleep/wake lifecycle. CAN acquisition starts during the 6.6-second minimum–maximum–minimum startup sweep, without the former 3-second delay. After the sweep, the display waits for RPM, speed, coolant/oil/intake temperatures, ECU voltage, pedal, boost, brake and all four tire pressure/temperature readings. It switches to live readings when these fields are available. Unconfirmed neutral/gear is not a readiness requirement. Waiting ends at 15 seconds from sweep start even if fields remain unavailable; those fields show `--`. The waiting screen is labeled as a demo, not live data. Fault or STOP cancels the ceremony immediately. GPIO13 stays on while powered. Existing request limits, reset lockout and no-automatic-retry protections remain.

**Disconnect gauge power when parking. This is not a low-power parking firmware.** An always-live OBD supply can drain the vehicle battery. GPIO13 remains connected to the TFT LED control input; all other wiring is unchanged.

## Display thresholds

These are illustrative display settings chosen for this project. They have not been verified as Hyundai limits or tire operating recommendations. TPMS measures conditions at the sensor. It cannot tell you how much grip is available.

| Indication | Entry | Clear |
|---|---|---|
| Oil reference | 130°C | 127°C or lower |
| Coolant | 110°C | 107°C or lower |
| Intake air | 60°C | 57°C or lower |

Oil and coolant warnings can appear together. Intake heat highlights only the ITK cell. Missing samples clear the affected indicator. A fresh oil reference of 30°C or below starts the warm-up band at 3,200 RPM. It moves in 50 RPM steps to 6,000 RPM at 85°C. During warm-up the arrows accelerate as RPM rises, turning red at 6,800 RPM. Missing oil temperature falls back to the fixed RPM scale without a warm-up completion message.

Each tire uses its own reference temperature. The color changes from blue to sky blue, green, orange and red at 25, 35, 55 and 70°C. Unavailable data is gray. Signed relative pressure in bar is the MAP minus BARO difference in kPa divided by 100. The former +0.60 bar display offset is gone.

## Shift guide and neutral display

The ten lamps and gear cell share a 120 ms dark interval. White starts at 5,000 RPM (650 ms on), yellow at 6,000 RPM (480 ms on), and red at 6,800 RPM (220 ms on). All ten lamps are active at 6,900 RPM. The same thresholds apply at a stop when fresh RPM is available and warm-up or thermal alerts are inactive. The striped area marks 6,900 RPM and above on the display.

`N EST` is a gear estimate. The gauge uses fresh zero speed and a recognized non-reverse response at a stop. When moving it also checks pedal release and the relationship between RPM and speed. There is no verified neutral-position PID for this vehicle. The STATUS build string identifies the thermal HUD revision.

## Build from source

Install Python and PlatformIO Core, then run from this `firmware` directory:

```sh
python -m platformio run -d experiments/obd_gauge_no_sleep -e esp32s3_obd_gauge_no_sleep
```

The configuration pins espressif32 6.13.0 and TFT_eSPI 2.5.43. Dependencies are downloaded by PlatformIO; generated caches are not included. Other environments inherited from the shared configuration are not release targets.

With a C++17 compiler on PATH, run the display regression from the same directory:

```sh
python experiments/obd_gauge_no_sleep/test_hud.py
```

The published build remaps local PlatformIO source paths via GCC’s `-ffile-prefix-map` flag. Build paths and metadata can affect hashes.

## Flash the release binary

Park, disconnect OBD and BEC power, and connect the board to USB only. Use the actual USB serial port (COM3 is only an example):

```sh
python -m pip install esptool==4.11.0
python -m esptool --chip esp32s3 --port COM3 --baud 115200 write_flash --flash_mode dio --flash_freq 80m --flash_size 16MB 0x0 firmware-merged.bin
```

Download `firmware-merged.bin` and verify it against `SHA256SUMS.txt` from the GitHub release. The merged image includes bootloader, partition table, boot_app0, and application. Padding between regions also overwrites existing data such as NVS within that address range. The application-only file belongs at `0x10000`, not `0x0`. This layout replaces the firmware and partition table; back up any custom board data first.

After flashing without OBD, the first CAN request may fault as expected under the unchanged protection policy. Restore the existing safe vehicle-power wiring and fully power-cycle for a vehicle test. Upload verification does not prove vehicle operation or power performance.

## Verification and limitations

Host checks cover no sleep-controller calls, startup sweep endpoints, return to actual/missing readings, GPIO13 remaining on for a 60-second zero-RPM display simulation, and the existing ten-minute paired-query tests with rate/error/STOP protection. Readiness tests cover minimum duration, missing TPMS, completion latching, timeout, STOP, timer wrap and renderer transition. The final release notes describe actual build/upload results. New-version road testing is not claimed.

## Dependencies and licensing

Third-party dependencies retain their own licenses. TFT_eSPI includes FreeBSD/MIT and other component notices; Arduino-ESP32 and ESP-IDF also contain separately licensed components. Included notices are in `THIRD_PARTY_NOTICES/`. See the pinned dependency distributions for their complete notices. No additional blanket open-source license is granted for the project-specific code by this publication.
