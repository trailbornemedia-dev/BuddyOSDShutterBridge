# Buddy OSD (based on ShutterBridge) – XIAO ESP32-C3 + Ra-02

*Deutsche Version: [BUDDY-OSD.de.md](BUDDY-OSD.de.md)*

Combined firmware: **ShutterBridge** (camera control over BLE + camera info in the OSD) and
**Buddy OSD** (distance, altitude difference and direction to your buddy over 433 MHz LoRa) on
**one** XIAO ESP32-C3 on **one** FC UART.

Based on ShutterBridge 0.3.1 by YarosFPV (https://github.com/YLabs-FPV/ShutterBridge, GPL-3.0-or-later).
Firmware version: `0.3.1-buddy5` (Buddy protocol v2, direction arrow).

This is an **unofficial, modified version** of ShutterBridge. It is not the official firmware and
not made by YarosFPV. Please report problems with this version here, not to the ShutterBridge project.
What was changed, and when: [NOTICE](NOTICE). License: GPL-3.0-or-later ([LICENSE](LICENSE)).

## Why

Two FPV pilots flying long range in the mountains keep losing sight of each other. With Buddy OSD,
each pilot sees live in the Betaflight OSD where the other quad is:

```
850M ↗ +40
 │   │  └─ altitude difference in m (+ = buddy higher, - = lower)
 │   └──── direction to the buddy, relative to your own nose (↑ = ahead)
 └──────── horizontal distance (850M, 1.2K, 12K)
```

It works with any radio link (Crossfire, ELRS, ...). Everything sits on the quad: GPS is required,
a compass is not.

## Differences from the original

| | |
|---|---|
| New board `xiao-esp32c3` | FC UART RX = D8 (GPIO8), TX = D7 (GPIO20), no status LED, LoRa on D1–D6 |
| New OSD field **Buddy** | selectable for every "Custom Msg" slot, default: **Custom Msg 3** |
| OSD text | `850M ↗ +40`: distance, arrow from the Betaflight font (16 directions, like the home arrow, relative to the nose), altitude difference; `?` = slower than 1 m/s |
| Status messages | `NO LORA`, `NO FC`, `NO BUDDY`, `BUDDY LOST 12S`, `BUDDY NO FIX`, `NO GPS FIX` |
| Web UI, **OSD** tab | live "Buddy OSD" card: OSD text, buddy ID, signal (RSSI/SNR), own GPS |
| Web UI, **System** tab | the pin picker shows XIAO names, e.g. "D7 (GPIO20)" |
| Radio (protocol v2) | 433.775 MHz, BW 250 kHz, SF7, CR 4/5, sync 0x12, 10 dBm, group 0x4D38, 18-byte packet, 3 packets/s – **identical** to the Arduino firmware `BuddyOSD.ino` v2 |

The buddy text uses a Custom Msg slot, **not the craft name**. Requires Betaflight 2025.12 or newer.

### Status messages

| Text | Meaning |
|---|---|
| `NO LORA` | no radio module found at power-up (only shown while disarmed; blank when armed) |
| `NO FC` | no fresh GPS data from the flight controller (> 3 s) |
| `NO BUDDY` | no packet from a buddy since power-up |
| `BUDDY LOST 12S` | last buddy packet is older than 3 s (seconds since then, up to 999) |
| `BUDDY NO FIX` | the buddy is sending without a GPS fix |
| `NO GPS FIX` | your own GPS has no fix |
| `850M ↗ +40` | normal operation |

## Protocol v2 (since buddy3): faster and predicted

| | v1 | v2 |
|---|---|---|
| Packets per second | 1 | 3 (modules take turns, no collisions) |
| Bandwidth / airtime per packet | 125 kHz / ~51 ms | 250 kHz / ~26 ms |
| Duty cycle (EU limit 10 %) | ~5 % | ~7.7 % |
| Packet content | position, altitude | + speed and course |
| Position | as received | predicted to "now" (dead reckoning) |
| GPS/attitude from the FC | 5 Hz | 10 Hz |
| OSD text | every 250 ms | every 100 ms |

**v1 and v2 can't hear each other** (different bandwidth). Update all modules at the same time,
including modules running the Arduino firmware (`BuddyOSD.ino` v2 with `BuddyCore.h` in the sketch
folder, https://github.com/trailbornemedia-dev/buddyosdarduino).

The tuning values are in `firmware/src/buddy/BuddyCore.h` (the same file is in the Arduino sketch):
`TX_INTERVAL_MS`, `PREDICT_ENABLED`, `PREDICT_LEAD_MS`, `PREDICT_MAX_MS`. Keep them identical on all
modules. The duty-cycle guard (`MAX_DUTY_CYCLE`, 9 %) prevents transmitting too often.

Range: 250 kHz costs about 3 dB compared to 125 kHz (about 70 % of the line-of-sight range).
At 10 mW on 433 MHz that still leaves several kilometres with line of sight.

## Direction arrow

The arrow uses the 16 arrow characters of the Betaflight font (0x60–0x6F), the same ones as the
home arrow, so it works with any goggles that support the Betaflight font.
Arrow up = buddy ahead, arrow right = buddy to your right.

This only works with **Custom Msg**: Betaflight converts the **craft name** to upper case, which turns
the arrow characters into letters. That's why Arduino modules that write to the craft name still show
degrees (`850M 90R +40`). In the Arduino sketch, `OSD_CUSTOM_MSG_SLOT 3` switches to Custom Msg 3
(Betaflight 2025.12+), which shows the arrow there too.

Prefer degrees over the arrow: set `DIRECTION_ARROW = false` in `BuddyCore.h`.

## Option A: prebuilt .bin with the browser flasher (no compiler)

File: `ShutterBridge-Buddy-XIAO-ESP32C3.bin` (4 MB, contains bootloader, firmware and Web UI).
The matching source code for every .bin is the Git tag with the same version number in this
repository, e.g. `v0.3.1-buddy5`.

1. Connect the XIAO to your PC over USB-C (Chrome or Edge on a PC, not on a phone).
2. Open https://espressif.github.io/esptool-js/.
3. Keep baud rate `460800` → **Connect** → choose the XIAO port
   (usually "USB JTAG/serial debug unit").
   If that fails: hold the **B** button (BOOT), briefly press **R** (RESET), release B, connect again.
4. Under "Program": **change Flash Address to `0x0`** (the default 0x1000 is wrong for the C3!).
5. Select the file `ShutterBridge-Buddy-XIAO-ESP32C3.bin`.
6. Press **Program** and wait for 100 %.
7. Unplug and replug USB (or press R).

This .bin also overwrites the settings storage: afterwards everything is back to factory defaults
(pair the camera again, set the channels again).

### Update with the browser flasher, keeping your settings

Instead of the large .bin, flash two files (use **Add File** to add a second row):

| Flash Address | File |
|---|---|
| `0x10000` | `Update-1-Firmware-0x10000.bin` |
| `0x310000` | `Update-2-WebUI-0x310000.bin` |

Then **Program**. Camera pairing, channels, OSD slots and pins are kept.
Don't press "Erase Flash".

## Option B: VS Code + PlatformIO (to build and modify it yourself)

1. Install VS Code and the **PlatformIO IDE** extension.
2. **File → Open Folder…** → open the `firmware` folder (it contains `platformio.ini`).
3. The first time, PlatformIO downloads the platform and libraries (takes a few minutes).
4. In the blue status bar, the environment **`env:xiao-esp32c3`** is already the default.
5. PlatformIO icon (ant head) on the left → **Project Tasks → xiao-esp32c3**:
   - **General → Upload** (builds and flashes the firmware)
   - **Platform → Upload Filesystem Image** (flashes the Web UI – needed once, and after changes in `data/`)
6. **General → Monitor** prints a status line every second, e.g.
   `buddy[3A7C] lora:ok gps:ok fix:1 sats:14 ... | OSD "850M d +40"` (d = arrow character 0x64 in the terminal).

"Upload" keeps the settings.

Command line (same result):
```
cd firmware
pio run -e xiao-esp32c3 -t upload
pio run -e xiao-esp32c3 -t uploadfs
```

Build your own .bin for the browser flasher:
```
pio run -e xiao-esp32c3 && pio run -e xiao-esp32c3 -t buildfs
esptool --chip esp32c3 merge-bin -o ShutterBridge-Buddy-XIAO-ESP32C3.bin \
  --flash-mode dio --flash-size 4MB \
  0x0 .pio/build/xiao-esp32c3/firmware.factory.bin \
  0x310000 .pio/build/xiao-esp32c3/littlefs.bin
```

## Setup after flashing

1. Connect your phone to the Wi-Fi **ShutterBridge** (password `shutterbridge`) and open `http://10.0.0.1`.
   The top of the page shows the version, e.g. **v0.3.1-buddy5**.
2. **Camera**: choose the camera type (GoPro or DJI Action), scan, pair.
3. **Channels**: assign AUX switches for recording etc.
4. **OSD**: one slot is set to **Buddy** (default Custom Msg 3). The "Buddy OSD" card below shows
   live whether the buddy is received.
5. **System → FC UART**: only change this if RX/TX are swapped on the module
   (e.g. **RX = D7 (GPIO20)**, **TX = D8 (GPIO8)**). Saving restarts the module.

## Solo flights without the LoRa module

Simply unplug the 8-pin connector to the LoRa case – **only while the quad is powered off**.
The module is only detected at power-up.

- Camera control and the other OSD fields keep working.
- The buddy slot shows `NO LORA` on the ground (as a reminder), **and is blank once armed**.
- GPS/attitude are not polled and nothing is transmitted.
- Web UI, OSD tab: "Solo mode".

**Important:** Never leave the module plugged in with only the 433 MHz antenna removed –
it would keep transmitting three times per second without an antenna. Always unplug the whole module.

## Betaflight

- Ports: enable **MSP** on the module's UART, 115200 baud (as for ShutterBridge).
  Don't use the UART that carries Serial RX.
- OSD: place the element **Custom Msg 3** (or the slot you set to "Buddy").
- GPS must be working on the FC (for position and altitude), otherwise `NO FC` / `NO GPS FIX`.
- Betaflight 2025.12 or newer (Custom Msg elements). Tested with 2025.12.2 and 2026.6.1.

## Radio and regulations

The radio settings are made for the EU (ERC/REC 70-03, 433.05–434.79 MHz: max. 10 mW e.r.p.,
duty cycle max. 10 %). Buddy OSD transmits at 10 dBm and the firmware limits its duty cycle to 9 %.
Other regions have other rules: check whether you may use 433 MHz like this where you fly
(in some countries, e.g. the USA, it is an amateur radio band). Never transmit without an antenna.

## Wiring (pin layout v2.1)

| XIAO | to |
|---|---|
| VUSB | FC 5 V |
| GND | FC GND |
| D8 (GPIO8) | FC TX |
| D7 (GPIO20) | FC RX |
| D1 / D2 / D3 | Ra-02 SCK / MISO / MOSI |
| D4 / D5 / D6 | Ra-02 NSS / DIO0 / RST |
| 3V3 / GND | Ra-02 3.3 V / GND |
| IPEX | 2.4 GHz antenna (Wi-Fi + Bluetooth) |

The Ra-02 gets 3.3 V from the XIAO's 3V3 pin, never 5 V. A Schottky diode (e.g. SS14) between FC 5 V
and VUSB is recommended; without it, a USB cable also powers the FC. Unplug the battery while flashing.

## Changed files

`firmware/platformio.ini`, `src/config.h`, `src/Board.cpp`, `src/main.cpp`,
`src/fc/FlightController.h`, `src/fc/BetaflightMsp.*`, `lib/msp/msp.h`,
`src/config/Settings.*`, `src/osd/OsdRenderer.*`, `src/net/WebConfig.*`,
`data/app.js`, `data/index.html`, `data/style.css`, new: `src/buddy/BuddyCore.h`, `src/buddy/BuddyLink.*`.
Summary with dates: [NOTICE](NOTICE). All changes in detail: comparison with the original commit
[`de3291d`](https://github.com/trailbornemedia-dev/BuddyOSDShutterBridge/compare/de3291d15f08ce2792133a4f060e71c606205157...main),
or locally `git diff de3291d -- firmware`.

The original boards (`esp32s3-zero`, `esp32c3-supermini`) still build, without Buddy OSD.

## Known limits

- **One buddy only:** the most recent packet wins. With 3+ modules the display jumps between buddies.
- **Fixed group ID** (`0x4D38`): every Buddy OSD module within radio range is received.
- **No compass:** direction = GPS bearing minus IMU yaw. After take-off or long hovering, the arrow
  can be off until you have flown straight for a moment. Below 1 m/s it shows `?`.
- **Altitude** is GPS altitude above sea level, 1 m resolution, not predicted.
- The radio module is only detected at power-up (no hot plug).
