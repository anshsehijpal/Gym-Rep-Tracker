# Wrist Rep Counter

ESP32 firmware for a wrist-mounted MPU6050 rep counter with a 128 × 64 SSD1306 OLED with two buttons. The display shows full and partial reps, calibration progress, and a rest countdown.

## Display modes

Rendered previews of the current sketch, using sample rep counts and timer values. These are not photographs of the physical display.

![OLED calibration, rep counting, rest countdown, timer settings, timer disabled, and software off](docs/images/oled-modes.png)

## Schematic

Exported from the local `wssdf.kicad_sch` design. [Open the scalable SVG](docs/images/schematic.svg) or [download the KiCad schematic](hardware/wssdf.kicad_sch). The schematic and fabrication archive have not been checked for revision equivalence.

![Rep counter circuit schematic](docs/images/schematic.png)

## 3D view

[![Angled 3D view of the assembled PCB](docs/images/pcb-3d.png)](hardware/pcb-3d.stl)

**[Open the interactive 3D model](hardware/pcb-3d.stl)** to rotate and zoom it on GitHub.

| Top | Bottom |
| --- | --- |
| ![Top of the assembled PCB](docs/images/pcb-3d-top.png) | ![Bottom of the PCB](docs/images/pcb-3d-bottom.png) |

Rendered from the KiCad layout. The plug-in modules, battery connector, and buttons are simplified models placed on the real pad positions, so check part heights and connector positions against your own modules before designing an enclosure.

## Repository layout

```text
repcountercode_final/
  repcountercode_final.ino   Main Arduino sketch
  RepCycleTracker.h         Movement cycle detection
tests/
  rep_cycle_test.cpp        Hardware-independent movement tests
.github/workflows/tests.yml  GitHub Actions test job
Makefile                    Local test command
hardware/                   PCB fabrication archive, 3D model, schematic, and notes
docs/images/                OLED previews, 3D renders, and schematic exports
```

## Hardware and pin assignments

The sketch targets an ESP32 with two I2C controllers. Choose the Arduino board profile that matches your actual ESP32 board.

| Connection | ESP32 GPIO / address |
| --- | --- |
| MPU6050 SDA | 21 |
| MPU6050 SCL | 22 |
| MPU6050 I2C address | `0x68` |
| OLED SDA | 25 |
| OLED SCL | 26 |
| OLED I2C address | `0x3C` |
| Power button | 32, switch to GND |
| Rest button | 33, switch to GND |

Buttons use internal pull-ups. Connect all grounds together. Power the modules according to their board specifications and use ESP32-compatible I2C logic levels.
## PCB files

The supplied [Gerber and drill ZIP](hardware/gerbertzip.zip) is included for PCB fabrication. See [hardware notes](hardware/README.md) for the layer list and verification status. The KiCad schematic and exported PNG/SVG images are included. A PCB layout source and schematic PDF are not included.

## Build and upload

1. Install the ESP32 board package in Arduino IDE.
2. Install these libraries with Library Manager, including their dependencies:
   - Adafruit MPU6050
   - Adafruit Unified Sensor
   - Adafruit GFX Library
   - Adafruit SSD1306
   - Adafruit BusIO
3. Open `repcountercode_final/repcountercode_final.ino`. Keep `RepCycleTracker.h` in the same folder.
4. Select your ESP32 board and serial port, then compile and upload.
5. Use Serial Monitor at **115200 baud** for calibration and count logs.

## Operation

- Start with two similar full-range reps. Both count toward the set once calibration succeeds.
- A completed excursion and return is classified against the calibrated range: **80% or more** is full, **60% to under 80%** is partial, and smaller movements are ignored.
- The minimum detected cycle range is 20 degrees, with a minimum duration of 450 ms. A return within 20% of the cycle range, limited to 4–12 degrees, completes a cycle.
- After 8 seconds without meaningful movement, the set ends and the rest timer starts. During calibration, inactivity clears the calibration after 10 seconds.
- A movement must change the tracked angle by at least 15 degrees from the last motion anchor to restart inactivity. Larger wrist adjustments can still extend the set.
- Tap POWER to toggle the software on/off state. This does not cut board power or enter ESP32 deep sleep.
- Hold REST for one second to open timer settings. Release, then tap REST to add 30 seconds. The timer wraps from five minutes to OFF. Hold again to leave settings.
- Rest defaults to one minute. Settings and counts are held in RAM and reset on reboot.

## Tuning and limitations

Thresholds and timeouts are grouped near the top of the sketch. `fullRepRangeRatio` and `partialRepRangeRatio` control classification; `meaningfulMotionAngle` controls inactivity sensitivity. Cycle departure, return, duration, and timeout limits are in `RepCycleTracker.h`.

The angle estimate uses the MPU6050 X-axis gyro and Y/Z accelerometer readings. Sensor mounting and exercise direction matter. Calibration learns movement range, not exercise form: beginning with partial reps can establish an incorrect baseline. Very slow reps, long pauses, and large wrist adjustments may need further tuning.

The sketch keeps the requested `mpu.begin(0x68)`, `enableCycle(false)`, and `enableSleep(false)` initialization sequence. It does not stop on MPU6050 initialization failure. Check wiring and sensor output if counts are missing.

## Tests

With a C++11 compiler and Make installed:

```sh
make test
```

The same tests run on GitHub pushes and pull requests. They cover repeated cycles, partial excursions, incomplete returns, fast bumps, movement in either direction, and small wrist movements. Tests validate cycle detection; they do not replace an ESP32 build or physical sensor testing.

## License

No license has been selected. Add a license before granting others permission to reuse or distribute the project.
