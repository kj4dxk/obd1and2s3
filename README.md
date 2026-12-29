# obd1and2s3

Arduino firmware for a GM 160-baud ALDL dashboard on the **800 × 480 Waveshare ESP32-S3-Touch-LCD-7**.

> [!IMPORTANT]
> Before flashing the firmware or using the serial monitor, set the board switch to **UART1** and plug your USB data cable into the **UART1 USB-C port**.

Open [Focused.ino](Focused/Focused.ino) for the touchscreen dashboard. Tap to cycle through live data, gauges and connection details. The firmware recognizes the 20-byte A058 and 23-byte A179 streams and can restore saved readings from microSD. See the [setup and logging guide](Focused/README.md) for wiring, board settings and validation status.

For serial debugging without the display, start with [ALDL160](ALDL160/README.md). Both sketches require a conditioned input. Keep raw vehicle voltage off GPIO6.

## Personal settings

The Connection page shows a placeholder for the van VIN by default. To customize it locally, create the Git-ignored file `Focused/VehicleLocal.h` and define `OBD_VAN_VIN` as a quoted string.

## Development

[OBD1and2](https://github.com/kj4dxk/OBD1and2) is the Windows companion. Place its checkout beside this repository for the Python decoder and log comparisons. The firmware builds independently.

- [Focused-tests](Focused-tests) contains host tests for rendering, decoding, logging and recovery.
- [ALDL-tests](ALDL-tests) contains the standalone receiver test.
- Generated previews, build products and local recordings stay out of Git.
- The bundled font data uses [DejaVu fonts](Focused/LICENSE_DEJAVU.txt).
