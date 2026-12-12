# Buddy OSD (basiert auf ShutterBridge) – XIAO ESP32-C3 + Ra-02

*English version: [BUDDY-OSD.md](BUDDY-OSD.md)*

Kombinierte Firmware: **ShutterBridge** (Kamera-Steuerung per BLE + Kamera-Infos im OSD) und
**Buddy OSD** (Entfernung, Höhenunterschied und Richtung zum Buddy per 433-MHz-LoRa) auf
**einem** XIAO ESP32-C3 an **einem** FC-UART.

Basis: ShutterBridge 0.3.1 von YarosFPV (https://github.com/YLabs-FPV/ShutterBridge, GPL-3.0-or-later).
Firmware-Version: `0.3.1-buddy5` (Buddy-Protokoll v2, Richtungspfeil).

Das ist eine **inoffizielle, veränderte Version** von ShutterBridge, nicht die offizielle Firmware
und nicht von YarosFPV. Fehler in dieser Version bitte hier melden, nicht beim ShutterBridge-Projekt.
Was wann geändert wurde, steht in [NOTICE](NOTICE). Lizenz: GPL-3.0-or-later ([LICENSE](LICENSE)).

## Was anders ist als beim Original

| | |
|---|---|
| Neues Board `xiao-esp32c3` | FC-UART RX = D8 (GPIO8), TX = D7 (GPIO20), keine Status-LED, LoRa an D1–D6 |
| Neues OSD-Feld **Buddy** | wählbar für jeden „Custom Msg“-Slot, Standard: **Custom Msg 3** |
| OSD-Text | `850M ↗ +40` – Entfernung, Pfeil aus dem Betaflight-Font (16 Richtungen, wie der Home-Pfeil, relativ zur Nase), Höhendifferenz; `?` = langsamer als 1 m/s |
| Statusmeldungen | `NO LORA`, `NO FC`, `NO BUDDY`, `BUDDY LOST 12S`, `BUDDY NO FIX`, `NO GPS FIX` |
| Web-UI, Tab **OSD** | Live-Karte „Buddy OSD“: OSD-Text, Buddy-ID, Signal (RSSI/SNR), eigenes GPS |
| Web-UI, Tab **System** | Pin-Auswahl zeigt XIAO-Namen, z. B. „D7 (GPIO20)“ |
| Funk (Protokoll v2) | 433,775 MHz, BW 250 kHz, SF7, CR 4/5, Sync 0x12, 10 dBm, Gruppe 0x4D38, 18-Byte-Paket, 3 Pakete/s – **identisch** zur Arduino-Firmware `BuddyOSD.ino` v2 |

Der Buddy-Text läuft über einen Custom-Msg-Slot, **nicht mehr über den Craft Name**.
Funktioniert mit Betaflight 2025.12 und neuer.

## Protokoll v2 (ab buddy3): schneller und vorausberechnet

| | v1 | v2 |
|---|---|---|
| Pakete pro Sekunde | 1 | 3 (abwechselnd getaktet, keine Kollisionen) |
| Bandbreite / Sendezeit pro Paket | 125 kHz / ~51 ms | 250 kHz / ~26 ms |
| Duty Cycle (EU-Grenze 10 %) | ~5 % | ~7,7 % |
| Paketinhalt | Position, Höhe | + Geschwindigkeit und Kurs |
| Position | wie empfangen | auf „jetzt“ vorausberechnet (Koppelnavigation) |
| GPS/Lage vom FC | 5 Hz | 10 Hz |
| OSD-Text | alle 250 ms | alle 100 ms |

**v1 und v2 sehen sich nicht** (andere Bandbreite). Alle Module gleichzeitig aktualisieren –
auch Module mit der Arduino-Firmware (`BuddyOSD.ino` v2 mit `BuddyCore.h` im Sketch-Ordner,
https://github.com/trailbornemedia-dev/buddyosdarduino).

Stellschrauben stehen in `firmware/src/buddy/BuddyCore.h` (gleiche Datei im Arduino-Sketch):
`TX_INTERVAL_MS`, `PREDICT_ENABLED`, `PREDICT_LEAD_MS`, `PREDICT_MAX_MS`. Auf allen Modulen gleich halten.
Der Duty-Cycle-Schutz (`MAX_DUTY_CYCLE` 9 %) verhindert, dass zu oft gesendet wird.

Reichweite: 250 kHz kostet rund 3 dB gegenüber 125 kHz (etwa 70 % der Reichweite bei freier Sicht).
Bei 10 mW auf 433 MHz bleiben das mehrere Kilometer Sichtverbindung.

## Richtungspfeil

Der Pfeil nutzt die 16 Pfeil-Zeichen des Betaflight-Fonts (0x60–0x6F), dieselben wie der
Home-Pfeil – funktioniert also mit jeder Brille, die den Betaflight-Font kann.
Pfeil nach oben = Buddy voraus, nach rechts = Buddy rechts von dir.

Nur über **Custom Msg** möglich: Betaflight schreibt den **Craft Name** in Großbuchstaben
und macht aus den Pfeil-Zeichen Buchstaben. Darum zeigen Arduino-Module, die in den Craft Name
schreiben, weiter Grad (`850M 90R +40`). Im Arduino-Sketch kann man mit `OSD_CUSTOM_MSG_SLOT 3`
auf Custom Msg 3 umstellen (Betaflight 2025.12+), dann kommt auch dort der Pfeil.

Lieber Grad statt Pfeil: in `BuddyCore.h` `DIRECTION_ARROW = false` setzen.

## Weg A: Fertige .bin mit dem Chrome-Flasher (ohne Compiler)

Datei: `ShutterBridge-Buddy-XIAO-ESP32C3.bin` (4 MB, enthält Bootloader, Firmware und Web-UI).
Der passende Quellcode zu jeder .bin ist der Git-Tag mit derselben Versionsnummer in diesem
Repository, z. B. `v0.3.1-buddy5`.

1. XIAO per USB-C an den PC (Chrome oder Edge am PC, nicht am Handy).
2. https://espressif.github.io/esptool-js/ öffnen.
3. Baudrate `460800` lassen → **Connect** → den XIAO-Port wählen
   (meist „USB JTAG/serial debug unit“).
   Klappt das nicht: **B**-Taste (BOOT) halten, **R**-Taste (RESET) kurz drücken, B loslassen, nochmal Connect.
4. Unter „Program“: **Flash Address auf `0x0` ändern** (Standard ist 0x1000 – falsch für den C3!).
5. Datei wählen: `ShutterBridge-Buddy-XIAO-ESP32C3.bin`.
6. **Program** drücken, warten bis 100 %.
7. USB kurz abstecken und wieder anstecken (oder R-Taste).

Die .bin überschreibt auch den Einstellungsspeicher: danach ist alles auf Werkseinstellung
(Kamera neu koppeln, Kanäle neu setzen).

### Update mit dem Chrome-Flasher, Einstellungen bleiben erhalten

Statt der großen .bin zwei Dateien flashen (mit **Add File** eine zweite Zeile anlegen):

| Flash Address | Datei |
|---|---|
| `0x10000` | `Update-1-Firmware-0x10000.bin` |
| `0x310000` | `Update-2-WebUI-0x310000.bin` |

Dann **Program**. Kamera-Kopplung, Kanäle, OSD-Slots und Pins bleiben erhalten.
Nicht „Erase Flash“ drücken.

## Weg B: VS Code + PlatformIO (zum Selberbauen und Ändern)

1. VS Code installieren, darin die Erweiterung **PlatformIO IDE**.
2. **File → Open Folder…** → den Ordner `firmware` öffnen (dort liegt `platformio.ini`).
3. Beim ersten Mal lädt PlatformIO Plattform und Bibliotheken (dauert einige Minuten).
4. Unten in der blauen Leiste ist die Umgebung **`env:xiao-esp32c3`** schon Standard.
5. PlatformIO-Symbol (Ameisenkopf) links → **Project Tasks → xiao-esp32c3**:
   - **General → Upload** (baut und flasht die Firmware)
   - **Platform → Upload Filesystem Image** (flasht die Web-Oberfläche – einmalig nötig und nach Änderungen in `data/`)
6. **General → Monitor** zeigt jede Sekunde eine Statuszeile, z. B.
   `buddy[3A7C] lora:ok gps:ok fix:1 sats:14 ... | OSD "850M d +40"` (d = Pfeil-Zeichen 0x64 im Terminal).

Bei „Upload“ bleiben die Einstellungen erhalten.

Kommandozeile (gleiches Ergebnis):
```
cd firmware
pio run -e xiao-esp32c3 -t upload
pio run -e xiao-esp32c3 -t uploadfs
```

Eigene .bin für den Chrome-Flasher erzeugen:
```
pio run -e xiao-esp32c3 && pio run -e xiao-esp32c3 -t buildfs
esptool --chip esp32c3 merge-bin -o ShutterBridge-Buddy-XIAO-ESP32C3.bin \
  --flash-mode dio --flash-size 4MB \
  0x0 .pio/build/xiao-esp32c3/firmware.factory.bin \
  0x310000 .pio/build/xiao-esp32c3/littlefs.bin
```

## Einrichten nach dem Flashen

1. Handy mit WLAN **ShutterBridge** verbinden (Passwort `shutterbridge`), `http://10.0.0.1` öffnen.
2. **Camera**: Kameratyp wählen (GoPro bzw. DJI Action), scannen, koppeln.
3. **Channels**: AUX-Schalter für Aufnahme usw. zuweisen.
4. **OSD**: ein Slot steht auf **Buddy** (Standard Custom Msg 3). Unten zeigt die Karte
   „Buddy OSD“ live, ob der Buddy empfangen wird.
5. **System → FC UART** nur ändern, wenn RX/TX am Modul vertauscht sind
   (Helion-Modul: **RX = D7 (GPIO20)**, **TX = D8 (GPIO8)**). Speichern startet neu.

## Solo-Flüge ohne LoRa-Modul

Den 8-poligen Stecker zum LoRa-Gehäuse einfach abziehen – **nur bei ausgeschaltetem Quad**.
Das Modul wird nur beim Einschalten gesucht.

- Kamera-Steuerung und die anderen OSD-Felder laufen normal weiter.
- Der Buddy-Slot zeigt am Boden `NO LORA` (als Erinnerung), **nach dem Armen ist er leer**.
- GPS/Attitude werden dann nicht abgefragt, gefunkt wird nichts.
- Web-UI, Tab OSD: „Solo mode“.

**Wichtig:** Nie das Modul angesteckt lassen und nur die 433-MHz-Antenne abschrauben –
es sendet sonst dreimal pro Sekunde ohne Antenne. Immer das ganze Modul abziehen.

## Betaflight

- Ports: am UART des Moduls **MSP** an, 115200 Baud (wie bisher für ShutterBridge bzw. Buddy).
- OSD: Element **Custom Msg 3** (bzw. den Slot, den du auf „Buddy“ gestellt hast) platzieren.
  Das alte **Craft Name**-Element brauchst du für Buddy auf diesem Quad nicht mehr.
- GPS muss am FC laufen (für Position und Höhe), sonst `NO FC` / `NO GPS FIX`.

## Funk und Vorschriften

Die Funkparameter sind für die EU ausgelegt (ERC/REC 70-03, 433,05–434,79 MHz: max. 10 mW e.r.p.,
Duty Cycle max. 10 %). Buddy OSD sendet mit 10 dBm und begrenzt den Duty Cycle in der Firmware auf 9 %.
Außerhalb der EU gelten andere Regeln: Prüfe vor dem Einsatz, ob 433 MHz bei dir so genutzt werden darf
(in manchen Ländern, z. B. den USA, ist das ein Amateurfunkband). Nie ohne Antenne senden.

## Verdrahtung (unverändert, Pinbelegung v2.1)

| XIAO | an |
|---|---|
| VUSB | FC 5 V |
| GND | FC GND |
| D8 (GPIO8) | FC TX |
| D7 (GPIO20) | FC RX |
| D1 / D2 / D3 | Ra-02 SCK / MISO / MOSI |
| D4 / D5 / D6 | Ra-02 NSS / DIO0 / RST |
| 3V3 / GND | Ra-02 3,3 V / GND |
| IPEX | 2,4-GHz-Antenne (WLAN + Bluetooth) |

## Geänderte Dateien

`firmware/platformio.ini`, `src/config.h`, `src/Board.cpp`, `src/main.cpp`,
`src/fc/FlightController.h`, `src/fc/BetaflightMsp.*`, `lib/msp/msp.h`,
`src/config/Settings.*`, `src/osd/OsdRenderer.*`, `src/net/WebConfig.*`,
`data/app.js`, `data/index.html`, `data/style.css`, neu: `src/buddy/BuddyCore.h`, `src/buddy/BuddyLink.*`.
Zusammenfassung mit Datum: [NOTICE](NOTICE). Alle Änderungen im Detail: Vergleich mit dem Original-Commit
[`de3291d`](https://github.com/trailbornemedia-dev/BuddyOSDShutterBridge/compare/de3291d15f08ce2792133a4f060e71c606205157...main)
bzw. lokal `git diff de3291d -- firmware`.

Die Originalboards (`esp32s3-zero`, `esp32c3-supermini`) bauen weiterhin, dort ohne Buddy.
