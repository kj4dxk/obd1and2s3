# Focused for Waveshare ESP32-S3-Touch-LCD-7

Open Focused.ino in Arduino IDE. Keep the headers alongside it. The standalone ALDL160 debug sketch is unchanged. Arduino IDE defaults to the 800 × 480 LCD-7 touchscreen. See [build variants](../README.md#display-hardware) for the 1024 × 600 LCD-7B.

## Build and connect

- ESP32S3 Dev Module, 16 MB flash, OPI PSRAM, USB CDC On Boot disabled, UART0 monitor at 115200 through the CH343. Tested compilation with Arduino-ESP32 3.3.0-alpha1. Requires IDF RMT partial receive. No extra Arduino libraries.
- GPIO6 is J8 pin 3 after the interface divider. Use a common ground on pin 2. Do not connect raw vehicle voltage to the ESP. Use a verified display power arrangement. This sketch does not resolve the experimental 3.3 V supply modification. Avoid external UART drivers on H3 while UART0 is in use.
- The panel uses the vendor RGB pin map, 16 MHz clock, 4/8/8 timing, and a 10-row bounce buffer. Wire uses GPIO8/9 for CH422G and GT911. The sketch does not read the separate ADS1115.
- Open the project in SOFTWARE DEVELOPMENT and compile with
  `arduino-cli compile -b esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,FlashSize=16M,PSRAM=opi Focused`

## Automatic microSD logging

Insert a FAT32 microSD before power-up. A 32 GB high-endurance microSDHC card is the recommended choice. The logger uses SPI MOSI 11, CLK 12, MISO 13, and CH422G output 4 as card select, following the [Waveshare SD demo](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/Arduino/Arduino-SDCard-Demo). It never formats a card. The Connection page reports SD state, saved frames and any queue drops. Mount or write failure leaves the dashboard running. Power down before removing the card. Reboot after inserting or replacing it.

The first confirmed live stream writes the three qualifying samples in order, then one row per accepted frame. No preview, benchmark or unconfirmed frames are recorded. The background task buffers up to 64 frames and flushes and syncs each row. A sudden power cut can still lose the last write or damage a FAT filesystem. A new file begins each boot with data, on stream length changes, and after 24 hours of log time. Files are never intentionally overwritten. The logger stops on a storage error instead of deleting old trips.

Copy the matching YYYYMMDD_HHMMSS_LOG.txt and YYYYMMDD_HHMMSS_LOG.meta.toml files together from /ALDL into your OBD1and2 log directory. The first contains tab-separated Time, raw bytes, US sensor values, flags and fault bits. The second selects A058 or A179 and the throttle calibration. Keep the filenames unchanged for desktop history.

### Startup and disconnects

At boot the SD task looks for the latest complete record in compatible timestamped A058 and A179 files in /ALDL. It checks the RAW column order and byte values, skips incomplete trailing lines and empty files, then rebuilds the table, flags and gauges from the raw data. The most recent continuous group with the same PROM supplies up to four displayed readings. The amber SAVED label and the Connection page's synthetic log time identify this snapshot. It remains separate from the live receiver, counters and SD writer.

Three matching fresh frames select the live stream, even when the saved profile differs. A late card read cannot overwrite live data. On signal loss the last accepted values stay visible and switch to STALE after five seconds. An interrupted or unconfirmed packet never replaces those values. When no valid log or live data exists the display shows WAITING.

### Synthetic time

The filename supplies whole seconds and Time supplies the offset in seconds to one decimal place, matching OBD1and2 history. The first confirmed sample on a blank card is 19700101_000000_LOG.txt at 0.0 seconds. During operation the S3 RTC-backed system clock measures elapsed time. At boot the writer checks the tails of timestamped files in /ALDL and starts the first sample exactly 86,400 seconds after the latest complete record. For example, 1970-01-01 00:11:29.9 resumes in 19700102_001129_LOG.txt at 0.9. This synthetic calendar does not measure time powered off. Moving all logs off the card resets the timeline. An interrupted trailing row is ignored on restart. If only orphan files exist at time zero, the next unused filename is used.

### Tests

Compile ../Focused-tests/logcheck.cpp as C++17 to logcheck.exe and run python -B logcheck.py in that directory. The test uses temporary files and the local OBD1and2 reader, history loader and validator. Regenerate LogSchema.h using log_schema.py only if the desktop format changes. Mounting, power loss and continuous recording on the actual hardware remain to be verified.

## Controls and readings

Tap anywhere to cycle through the sensor table, ten gauges, connection details and back to the table. A hold counts once. Send s for sensors, g for gauges, c for connection details or f for the auxiliary status flags page over UART0. Tap once on the flags page to return to sensors. While waiting, send 1 for the 1991 preview, 2 for the 1992 preview or 0 to exit. Preview frames stay separate from live history. No demo data is shown at startup. The first confirmed live profile cancels preview.

The highlighted column is the newest complete frame. Columns -1 through -3 show previous values in the same units. Status flags show set bits filled and clear bits outlined. Oxygen feedback uses orange for rich and blue for lean. Gray indicates unavailable. Reference activity is the percentage of received frames with MW2 bit 2 set during the last minute. The footer shows oxygen feedback loop state, idle flag, torque converter clutch solenoid command and the ECM park/neutral input. The command does not prove mechanical lockup. Sample age is on the connection page. After five seconds the readings dim and STALE appears. Nominal values are comparison references for the two 5.7 L vehicles. They are not fault thresholds.

## Gauges and timing

The two rows of five follow g2500_aldl/gauges.py. The numeric inset always shows the decoded value, even outside the dial range. Red ends indicate scale limits. The A179 tach uses the desktop 1992 G2500 5.7 L display reference of 4,000 rpm, not a verified limiter. Green marks comparison values, white ticks show observed extremes during this session for the current profile and PROM, and cyan shows the A179 commanded idle speed when available. Rebooting clears the extremes. A058 provides no idle command. Demo values never populate the live bounds.

On the bench before live reception, send lowercase b at 115200 for ten seconds of animated synthetic A179 gauges. Tap or send 0 to cancel. A confirmed live stream preempts the test. The TEST line gives completed full-frame submissions per second, VSYNC frequency, mean CPU render time and mean bitmap submission time. The ten-second window includes touch polling and ALDL processing. Submissions count queued swaps. Check the physical screen separately for tearing. The nominal scan limit is 16,000,000 / (820 x 500) = 39.02 Hz. A 160-baud payload arrives roughly every 1.2 to 1.35 seconds. Normal operation redraws readings only on changes, page switches and stale transitions. The connection page refreshes every 250 ms to track sample age and detection progress.

The sketch uses the ESP-IDF RGB driver included with Arduino-ESP32. The scale uses a precomputed direction table. LVGL is a good alternative for reusable widgets and more pages, but migrating alone does not establish an FPS gain. Compare the same workload and RGB timing first.

- [Espressif RGB panel and PSRAM bandwidth](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html)
- [LVGL partial rendering](https://docs.lvgl.io/9.2/porting/display.html)
- [Waveshare display examples](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-7)

## Automatic vehicle profiles

The profile selects decoding and configured vehicle details. Both profiles use the owner-confirmed 700R4 automatic and 5.7 L L05 V8 TBI. VIN, ECM, mask and transmission are reference information supplied by the owner. The receiver does not query them.

| Stream | Configured vehicle | Expected ECM | Mask | WinALDL |
| --- | --- | --- | --- | --- |
| A179, 23 bytes | 1992 GMC G2500 Vandura | 16146299 unverified | $99 unverified | 16144288 |
| A058, 20 bytes | 1991 GMC C1500 2WD | 1227747 provisional | $42 unverified | 1227747 |

Both decoders are available automatically. A058 still needs live vehicle verification. The connection page shows the last accepted payload with PROM bytes highlighted in cyan. Sample age shows seconds since the last accepted frame. Interval / avg pairs the latest accepted interval in milliseconds with the rolling frequency in Hz (1000 times the count divided by total milliseconds for up to eight intervals). A dash replaces the rate while waiting, in demo mode, when stale or without a valid interval. Accepted frames and sync losses accumulate since boot across profiles. Sync losses count invalid frames or loss of framing on the selected polarity. They do not measure every missing packet. During a new match the old payload stays visible until confirmation, with STALE after five seconds. Demo mode uses simulated payloads and hides receiver statistics.

## Recovery and diagnostics

ClusterConfig.h contains the board pin assignments, pulse and timeout settings, display timings, vehicle details and reference ranges. The renderer remains specific to 800 x 480. The footer shows SAVED for restored history or SAMPLE for the built-in G2500 example with no confirmed data, LIVE during reception and STALE after five seconds without a frame or immediately on receiver interruption. DEMO and TEST identify synthetic data.

The Connection page displays the last frame interval and the mean rate over up to eight intervals. The receiver reconstructs sample boundaries from the RMT durations within each capture transaction. Mean 0 / 1 gives the average active widths in microseconds for each bit class in the last accepted frame, including sync. RX errors separates framing losses from queue overruns. A queue overflow clears the capture queue and forces fresh confirmation while preserving the current log, totals and last readings. Failed receiver restarts retry every 500 ms. After three I2C errors or an absent controller, touch initialization retries on a two-second timer with separate reset and settle stages.

The panel uses two driver-owned RGB565 framebuffers and 10-row bounce buffers. The driver switches at the frame boundary and signals when the previous buffer is reusable. Connection fields are cached separately for each buffer. A steady sample age refresh only repaints the age field. Other pages redraw on changes. Verify scan stability, touch recovery, card access and actual FPS on hardware.

The host suite includes alternating-buffer pixel comparisons and replay with delayed callbacks. Run python recovery.py zig c++ from Focused-tests with Zig on PATH to simulate failed receiver rearming and touch disconnects.

## Stream handling

Based on kj4dxk/OBD1and2 at 7efdab7, especially van_display.py, g2500_aldl/transport.py, decoder.py, a058.py, a179.py, nominals.py and the color helpers. The local reference checkout is ../../OBD1and2. This port measures RMT pulse widths directly instead of using the desktop USB adapter. Both polarities are tried. It accepts MSB-first 160-baud data with a zero before each byte and nine ones for sync. Frames are committed on the following sync. Three matching lengths, PROM IDs and pulse polarities confirm a profile. Five seconds without an accepted sample requires a fresh match. Accepted frames are also printed in hex. There is no packet checksum. The profile identifies the stream format, not a unique ECM or vehicle.

- A058, 20 bytes, 1991 C1500. No idle target, scaled TPS or fuel pump voltage. The space is used for taller rows.
- A179, 23 bytes, 1992 G2500. All 17 sensor and related status rows are visible together.

The sibling Focused-tests directory contains the exact RGB565 renderer previews and decoder comparisons. Build check.cpp as C++17 and run it there, then run python -B check.py with Pillow and the reference checkout present. Fonts are rasterized DejaVu Sans and DejaVu Sans Bold. Run python Focused-tests/fonts.py from SOFTWARE DEVELOPMENT with Pillow and Matplotlib to regenerate them. See LICENSE_DEJAVU.txt.

The desktop tests use simulated pulses and payloads. The LCD, touch orientation, vehicle waveform and on-device reception still need a physical test.


## 1991 C1500

For A058 the Sensors table shows Michael Donini's warm-idle comparisons for RPM, IAC, coolant, MAP and battery voltage. Throttle voltage appears beside the row name. Orange throttle readings flag a closed or wide-open comparison outside the expected range. These comparisons do not establish faults. The A179 table is unchanged.
