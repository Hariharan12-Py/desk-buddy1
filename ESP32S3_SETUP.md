# ESP32-S3 SuperMini + SSD1306 setup

This branch adapts the original eyes sketch for an SSD1306 128x64 I2C OLED. It has not been compiled or tested on physical hardware.

- Sketch: `eyes/eyes.ino`. Install U8g2, ChronosESP32, NimBLE-Arduino, and ESP32Time as listed in the original README.
- Select the ESP32-S3 board matching your installed board package; enable USB CDC on boot if needed. Check available app partition space for Wi-Fi and BLE.
- Proposed signal pins inherited from the original sketch: OLED SDA GPIO8, SCL GPIO9, TTP223 output GPIO2. Verify these are exposed and free on your exact S3 SuperMini before wiring. Connect OLED and touch power to a compatible 3.3 V supply and common ground. Confirm the OLED pin labels.
- Copy `eyes/secrets.example.h` to `eyes/secrets.h` locally and edit your Wi-Fi settings; do not commit credentials. Wi-Fi clock and messaging need a connection.
- Battery sensing is disabled until a suitable circuit and ADC pin are verified. Start with USB power.
- The original SH1106-specific edge wipe is not called on SSD1306.
- The upstream README and other test sketches still describe the original C3 and SH1106 build; do not follow its board-specific wiring blindly.
- Hardware behavior, Bluetooth notifications, timing, and display address remain to be verified. The Chronos phone integration uses Android.
