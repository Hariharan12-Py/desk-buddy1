# Desk Buddy

A tiny desk robot with animated eyes. It reacts to your touch, shows the time, reminds you to drink water, runs a focus timer, sleeps at night, and shows your phone notifications over Bluetooth.

Built step by step on an **ESP32-C3 Super Mini** with a **0.96" OLED** screen, a **touch sensor** and a small **LiPo battery**.

## What it does

| Touch | Action |
|---|---|
| Tap | Next mood (normal, happy, sleepy, surprised, angry, love). During focus: shows time left |
| Double tap | Clock (with battery %) |
| Hold 1 s | Automatic moods |
| Hold 3 s | Start / stop a 25-minute focus timer (then 5-minute break) |

- **Sleeps** after 5 minutes with no touch, and at night (11 PM to 7 AM). Tap to wake.
- **Water reminder** every 45 minutes (waits during night and focus).
- **Messages from your phone** over Wi-Fi: open `http://deskbuddy.local` on the same network.
- **Bluetooth** with the Android **Chronos** app: wakes up happy when you arrive, gets sleepy when you leave, shows notifications and incoming calls.
- **Low-battery icon** on the eyes screen (needs the 2-resistor divider, see step 6).

All times can be changed at the top of [`eyes/eyes.ino`](eyes/eyes.ino) under `settings you can change`.

## Interactive wiring guides

Click through these step by step in your browser:

- [Screen (OLED) wiring](https://manojkanur.github.io/desk-buddy/docs/oled-wiring.html)
- [Battery and charger wiring](https://manojkanur.github.io/desk-buddy/docs/battery.html)

## Parts

| Part | Notes |
|---|---|
| ESP32-C3 Super Mini | The brain. Has Wi-Fi and Bluetooth (BLE only) |
| 0.96" OLED, I2C, 4 pins | Ours is an **SH1106** chip (address 0x3C). SSD1306 boards need one line changed |
| TTP223 touch sensor | Works through thin plastic (1–2 mm) |
| TP4056 charger board (USB-C) | The version with **OUT+ / OUT−** pads (has battery protection) |
| 3.7 V LiPo battery | Check the mAh, see step 6 |
| Small slide switch | On/off, and protects the board when you plug in USB |
| 2 equal resistors (e.g. 100 kΩ) | Optional, for battery % |
| Thin wire, solder, heat-shrink, hot glue, foam tape | |
| 3D printed case | [`case/desk-buddy-case.zip`](case/desk-buddy-case.zip) (unzip to get the STL) |

## Wiring

Top view of the ESP32-C3 Super Mini, USB port facing up:

```
 left side          right side
   5                  5V   <- TP4056 OUT+ (through the switch)
   6                  G    <- all grounds
   7                  3.3  <- OLED VCC, touch VCC
   8  <- OLED SDA      4
   9  <- OLED SCL      3   <- battery divider middle (optional)
  10                  2   <- touch I/O
  20                  1
  21                  0
```

| From | To |
|---|---|
| OLED GND | ESP32 G |
| OLED VCC | ESP32 3.3 |
| OLED SCL (or SCK) | ESP32 9 |
| OLED SDA | ESP32 8 |
| Touch VCC | ESP32 3.3 (or chain from OLED VCC) |
| Touch GND | ESP32 G (or chain from OLED GND) |
| Touch I/O | ESP32 2 |
| TP4056 OUT− | ESP32 G |
| TP4056 OUT+ | switch, then ESP32 5V |
| Battery + / − | TP4056 B+ / B− |

The ESP32 has only one 3.3 and one G pin, so chain the wires: ESP32 3.3 → OLED VCC → touch VCC, and the same for G.

> **Check the labels on your OLED.** Some boards put VCC first, others GND first. Swapping them can damage the screen.

## Step by step

Each step adds one thing and has a test sketch, so you always know what works.

### Step 1: board alive
Plug the ESP32-C3 into USB and upload [`hello/hello.ino`](hello/hello.ino). The blue LED blinks and the serial monitor prints "Desk Buddy alive!".

### Step 2: screen
Wire the OLED (4 wires above). Upload [`oled-test/oled-test.ino`](oled-test/oled-test.ino): it scans I2C and tries both SSD1306 and SH1106 drivers, so you find out which chip you have. Interactive visual guide: [open the OLED wiring guide](https://manojkanur.github.io/desk-buddy/docs/oled-wiring.html).

### Step 3: eyes
Upload [`eyes/eyes.ino`](eyes/eyes.ino) (see "Upload" below). Two eyes blink and look around.

### Step 4: touch
Wire the touch sensor. Tap: the mood changes. If nothing happens, upload [`pinfind/pinfind.ino`](pinfind/pinfind.ino) and touch the sensor: it prints which pin your I/O wire is on.

### Step 5: Wi-Fi clock and water reminder
Copy `eyes/secrets.example.h` to `eyes/secrets.h` and put your Wi-Fi name and password in it. Upload again. Double tap shows the time (India time by default; change both `IST-5:30` in the code for another time zone).

### Step 6: battery
Interactive visual guide with every wire: [open the battery guide](https://manojkanur.github.io/desk-buddy/docs/battery.html).

- Battery to TP4056 **B+ / B−**, TP4056 **OUT+ → switch → ESP32 5V**, **OUT− → G**.
- **The TP4056 charges at 1 A by default.** That is too much for a battery under about 1000 mAh. For small batteries, change the R-PROG resistor on the board for a lower current, or use a 1000 mAh+ battery.
- **Never have the battery switched on while USB is plugged into the ESP32.** Turn the switch off first. Charge through the TP4056 USB port.
- For battery %: two equal resistors from OUT+ to pin 3 to G.

### Step 7: Bluetooth and phone
The ESP32-C3 has Bluetooth Low Energy only, so it **won't appear in your phone's normal Bluetooth list**.

1. Install **Chronos** from the Play Store (Android).
2. Allow Nearby devices, Location and Notification access.
3. In the app, scan and pick **Desk Buddy**. Happy eyes = connected.

### Step 8: solder and put it in the case
Test everything with loose wires first. Then:

1. Remove the header pins from the OLED and touch sensor, and solder thin wires straight to the pads. Label each wire.
2. Solder the other ends into the ESP32 holes from the top. Keep the USB-C port free.
3. Test with USB only (battery switch off).
4. Solder the battery side last. Tape the OUT+ wire end until you solder it: the battery is live.
5. Heat-shrink or tape every joint. Tape under the ESP32.
6. Hot glue the screen by its corners (never on the glass), hot glue the boards, foam tape for the battery (no hot glue on the battery).
7. Test again, then close the case.

## Upload

Using [arduino-cli](https://arduino.github.io/arduino-cli/):

```sh
arduino-cli core install esp32:esp32
arduino-cli lib install U8g2 ChronosESP32 NimBLE-Arduino ESP32Time

arduino-cli compile --upload -p /dev/cu.usbmodem* \
  --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=huge_app eyes
```

- `huge_app` is needed: Wi-Fi + Bluetooth + web page is bigger than the default space.
- `CDCOnBoot=cdc` makes the serial monitor work over the USB-C port.
- In the Arduino IDE: board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Huge APP**.

Tested with ChronosESP32 1.9.1, NimBLE-Arduino 2.6.0, ESP32Time 2.0.6, U8g2 2.36.19.

## Troubleshooting

| Problem | Fix |
|---|---|
| Screen black | Your chip may be SSD1306 instead of SH1106. Run `oled-test` and change the `U8G2_SH1106_...` line |
| Random dots on the screen edge | Normal for SH1106 (132 columns); the code clears them at start |
| Touch does nothing | Run `pinfind` to see which pin the I/O wire is on |
| Not in phone Bluetooth list | Expected. Use the Chronos app, not phone settings |
| `deskbuddy.local` won't open | Phone and buddy must be on the same Wi-Fi. Office Wi-Fi often blocks device-to-device traffic |
| Upload fails | Close any serial monitor or browser tab using the port. Hold BOOT, tap RESET, release BOOT, upload again |
