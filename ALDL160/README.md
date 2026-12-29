# ALDL160 on Waveshare ESP32-S3-Touch-LCD-7

Open ALDL160.ino with Aldl160.h alongside it. Tested build with Arduino-ESP32 3.3.0-alpha1, ESP32S3 Dev Module, USB CDC On Boot disabled. Requires ESP-IDF RMT partial RX support. Use the CH343 USB-to-UART connection, UART0 at 115200 8N1. GPIO43/44 also go to H3. Leave other UART drivers disconnected during debugging.

Use the conditioned signal from 043-0097-001 J8 pin 3 and common ground on pin 2. GPIO6 is a digital input with pulls disabled. Never apply raw vehicle voltage directly. Avoid tying separate USB and modified 3V3 supplies together. Scope J8 first. The assumed 5 V ECM with 10k pullup gives roughly 3 V high before leakage or loading.

SYNC starts each hex dump. Send lowercase i to toggle long HIGH vs long LOW for a one. Look for repeated groups of consistent length and plausible changing bytes. No fixed ECM definition, checksum validation or conversion to engineering units. Passive reception only. No diagnostic mode request or 8192-baud support.

Bench check with vehicle disconnected and a common-ground 0-to-3.3 V pulse generator at the isolated display input. Repeat 111111111 000100000 000001111. Each bit lasts 6250 us. Drive high for 5250 us for a one or 500 us for a zero, then low for the remainder. Expect SYNC 20 0F repeatedly. Host tests exercise simulated data only. Actual capture, signal levels and vehicle mode remain to be verified.

https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7/ESP32-S3-Touch-LCD-7-Sch.pdf
https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html
https://techedge.com.au/vehicle/aldl160/aldl160b.htm
