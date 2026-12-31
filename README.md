# obd1and2s3

Arduino firmware for a GM 160-baud ALDL dashboard on the **Waveshare ESP32-S3-Touch-LCD-7** and **ESP32-S3-LCD-7B**.

## 1991 road tests

With live A058 data, tap past Connection for the road-test page or send lowercase `r` over UART1 at 115200. It shows O2 activity, estimated BLM cells, loop changes and readings immediately before the latest running-to-zero transition, including key-off. The session resets on reboot, PROM or stream change.

Use two fingers or send `m` to mark the latest live frame on SD. Keep the matching .marks.jsonl file with the log. Use [Windows Road report](https://github.com/kj4dxk/OBD1and2/blob/main/docs/C1500-Integration.md#road-tests-for-published-a058) for baseline comparisons and longer snapshots.

## Latest downloads

| Platform and project | Download |
| --- | --- |
| [Windows x64](https://github.com/kj4dxk/OBD1and2#readme) | [Windows EXE](https://github.com/kj4dxk/OBD1and2/releases/latest/download/OBD1and2.exe) |
| [Android 10+ · KIDS712](https://github.com/kj4dxk/OBD1and2/tree/main/android) | [Latest Android APK](https://github.com/kj4dxk/OBD1and2/releases/download/android-latest/OBD1and2-Android.apk) |
| [Waveshare ESP32-S3](https://github.com/kj4dxk/obd1and2s3#readme) | [Touch LCD-7 · 800 × 480](https://github.com/kj4dxk/obd1and2s3/releases/latest/download/OBD1and2-Touch7.bin) · [LCD-7B · 1024 × 600](https://github.com/kj4dxk/obd1and2s3/releases/latest/download/OBD1and2-LCD7B.bin) |

Android builds use a dedicated release signature. Export logs and uninstall any debug build before installing a release for the first time. Check the [S3 flashing instructions](https://github.com/kj4dxk/obd1and2s3/releases/latest) before writing a full flash image.

The 1991 C1500 A058 warm-idle ranges and throttle comparisons come from [Michael Donini’s ALDL project](https://github.com/michaeldonini/aldl) at `9c9ddb8` (access may be required). See the [integration notes](https://github.com/kj4dxk/OBD1and2/blob/main/docs/C1500-Integration.md) for reference conditions and Windows features.

> [!IMPORTANT]
> Before flashing the firmware or using the serial monitor, set the board switch to **UART1** and plug your USB data cable into the **UART1 USB-C port**.

![Waveshare ESP32-S3 LCD-7B on the bench showing the Sensors table and waiting for engine data](docs/screens/waveshare-7b.jpg)

*The 1024 × 600 Waveshare LCD-7B running the [7B build](#display-hardware). The Sensors screen shows nominal values while it waits for engine data.*

Open [Focused.ino](Focused/Focused.ino) for the touchscreen dashboard. Tap to cycle through live data, gauges and connection details. The firmware recognizes the 20-byte A058 and 23-byte A179 streams and can restore saved readings from microSD. See the [setup and logging guide](Focused/README.md) for wiring, board settings and validation status.

For serial debugging without the display, start with [ALDL160](ALDL160/README.md). Both sketches require a conditioned input. Keep raw vehicle voltage off GPIO6.

## Dashboard screens

Tap anywhere to cycle through **Gauges → Connection → Sensors → Gauges**. Holding a finger down counts as one tap. You can also send a lowercase key in the serial monitor at **115200 baud**. The Flags screen opens with `f` only.

These previews use simulated ALDL frames. The Connection example shows what the receiver reports after it locks onto a stream.

### Sensors · `s`

The startup screen compares **Latest** with the nominal reference and the previous three readings. The `-1` column is one frame old and `-3` is three frames old. The bottom strip shows fuel loop mode, idle state, torque converter clutch (TCC) and gear status.

The 1992 G2500 example uses A179 and shows 17 rows. The 1991 C1500 uses A058, which omits idle speed target, scaled throttle and fuel pump switch voltage. Its 14 rows use the extra space for taller text.

![Sensors showing RPM, coolant, fuel trim and three prior samples](docs/screens/sensors.png)

### Gauges · `g`

Ten dials pair a needle with a numeric reading. The top row shows engine speed, road speed, coolant temperature, throttle position and manifold pressure. The bottom row shows oxygen sensor voltage, battery voltage, idle air control steps and long-term (BLM) and short-term (INT) fuel trims. White tick marks show the low and high readings observed.

![Ten gauges in two rows with needles and digital readouts](docs/screens/gauges.png)

### Connection · `c`

Use this screen to check whether the ECM is sending fresh data. The left side identifies the vehicle profile, decoder, frame length and PROM ID. The expected ECM and mask are configured references. The receiver confirms the stream after three matching frames.

On the right, **Sample age** tells you how old the last reading is. **Interval / avg** pairs the latest frame interval in milliseconds with the average rate over up to eight intervals. For example, 1181 ms between frames is about 0.85 Hz. Check the pulse polarity, sync losses, queue errors and raw hexadecimal payload when troubleshooting. The bottom strip reports microSD logging status.

![Simulated A058 connection showing a 20-byte payload, update rate and SD status](docs/screens/connection.png)

### Status flags · `f`

The two columns show individual ECM bits for the current frame and the three preceding frames. Green filled dots mean on and red rings mean off. For oxygen feedback, orange means rich and blue means lean. Use this view to spot transitions such as entering closed loop or engaging the TCC. Tap once or send `s` to return to Sensors.

![Status flags showing four samples of each ECM bit and the color legend](docs/screens/flags.png)

### Reading the data status

| Indicator | Meaning |
| --- | --- |
| SAMPLE | Four simulated G2500 frames appear until saved history or live data arrives. The logger never records these frames. |
| SAVED | Readings restored from microSD at startup. Connection shows the recorded log time. |
| LIVE | The receiver has confirmed the ALDL stream. |
| STALE | No fresh frame for five seconds. The last readings stay visible. |
| DEMO | Simulated data. While waiting, send `1` for the 1991 preview or `2` for 1992. Send `0` to exit. |

## Display hardware

| Waveshare model | Resolution | Controls and build |
| --- | --- | --- |
| ESP32-S3-Touch-LCD-7 | 800 × 480 | `Touch7` (Arduino IDE default) fills the panel and enables GT911 touch. |
| ESP32-S3-LCD-7B, no touch | 1024 × 600 | `LCD7B` centers the 800 × 480 dashboard and uses serial controls. |

Both variants boot to Gauges. Run `./Build-Display.ps1` from PowerShell with Arduino CLI on PATH to compile both without uploading. Use `-Variant Touch7` or `-Variant LCD7B` for one build. Pass `-Cli` with the executable path if needed. The script stores flash files under `build/Touch7` and `build/LCD7B` and selects the panel with `OBD_LCD7B` (0 or 1).

The two panels share the 16 RGB data pins and four timing pins. The 7B requires different LCD timing, framebuffer stride and backlight control. Use the [Waveshare 7B example](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-7B/tree/master/examples/Arduino/examples/06_LCD) for the hardware settings.

## Personal settings

The Connection page shows a placeholder for the van VIN by default. To customize it locally, create the Git-ignored file `Focused/VehicleLocal.h` and define `OBD_VAN_VIN` as a quoted string.

## Development

[OBD1and2](https://github.com/kj4dxk/OBD1and2) is the Windows companion. Place its checkout beside this repository for the Python decoder and log comparisons. The firmware builds independently.

- [Focused-tests](Focused-tests) contains host tests for rendering, decoding, logging and recovery.
- [ALDL-tests](ALDL-tests) contains the standalone receiver test.
- Selected screen previews live in `docs/screens`. Build products, test output and local recordings stay out of Git.
- The bundled font data uses [DejaVu fonts](Focused/LICENSE_DEJAVU.txt).
