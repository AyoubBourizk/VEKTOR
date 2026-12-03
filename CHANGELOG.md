# Changelog

## 3.1.0 (2026): VEKTOR, reliable Wi-Fi control

- The robot is now called **VEKTOR**: Wi-Fi network `VEKTOR`, http://vektor.local, OTA name `vektor`.
- **Reliable ESP8266 → Uno link.** Every command has a checksum, important ones are acknowledged and resent with random jitter, and duplicates are ignored. Before, about 10% of website commands were silently lost (25% in radar mode) because SoftwareSerial is half-duplex.
- **Non-blocking buzzer and obstacle scan.** The Uno no longer stops listening for up to 4 s while it honks or looks around, and STOP now interrupts an auto-mode scan.
- **Captive portal.** Phones open the dashboard automatically when they join the robot's Wi-Fi.
- **Link diagnostics.** The dashboard header shows the round-trip time and lost commands, and a TEST LINK button sends 15 acknowledged pings.
- The Uno reports how many corrupted frames it rejected, and the ESP sends a keep-alive ping every 2 s.

## 3.0.0 (2026): advanced features

### New modes and driving
- **Follow-me** (`W`), **Patrol** (`P`) and **Line follower** (`N`) modes.
- **Smooth speed ramps.** All driving is now tank drive (signed PWM per side), and the brake lights come on while slowing down.
- **Joystick** tank drive command `D:<left>,<right>`, with a 500 ms dead-man stop.
- **MPU6050 gyro** (optional, raw I2C): heading hold when driving straight, precise `TURN:<deg>`, and yaw in the telemetry.
- **EEPROM settings** with `SET:<key>=<value>`, `GET` and `DEFAULTS`.
- Auto mode turns by an exact angle toward the clearer side.

### ESP8266
- **WebSocket** telemetry at 10 Hz, with an HTTP fallback.
- **OTA** updates, **mDNS** (`robot.local`), optional **home Wi-Fi** (AP+STA), and a settings page saved in LittleFS.
- **Teach & replay** of routes driven from the dashboard.
- Reads the 3 IR line sensors (D5–D7) and the battery voltage (A0), and sends a low-battery warning.
- New dashboard:
  - modes bar, virtual joystick and D-pad;
  - radar map, distance chart, gyro compass, motor bars and line sensors;
  - teach controls, obstacle log, robot and Wi-Fi settings.

### Hardware (pin changes)
- Rear lights moved A4 → **A1**. Front LEDs are now wired straight to **5 V**.
- **A4/A5** = I2C for the MPU6050. Battery sense moved to the NodeMCU **A0** (560 kΩ).
- Uno ↔ ESP link is now **19200** baud.

### Docs
- README banner, enhanced photos, app screenshots and an app setup guide.
- Concept render of a body shell that keeps the sensor's 180° sweep.
- `tools/enhance_photos.py` and `tools/concept_shell.py` rebuild every image.

## 2.0.0 (2026): GitHub release

### Hardware / wiring
- **New pin map.** The original firmware put LEDs on D4, D5 and D12 and the ESP8266 TX on D3. Those pins belong to the L293D motor shield, so the lights and motors interfered with each other. The LEDs now use A1, A3 and A4, and the ESP8266 link uses D2 and D13.
- **New wiring diagram** (`hardware/wiring-diagram.svg`) that matches the firmware. The old Fritzing file was wrong and has moved to `docs/legacy/`.
- Added red rear/brake lights on A4 (described in the report but missing from the code).
- Added an optional battery voltage divider on A5.

### Arduino Uno firmware
- Bluetooth, voice and web commands now go through a single command parser. This removes a lot of duplicated code.
- Fixed: switching mode set the speed to 0, so the car didn't move afterwards.
- Fixed: the obstacle check skipped the remaining queued commands.
- Fixed: automatic mode only accepted `M`. It now also accepts `manual` and `stop`.
- Radar sweep is non-blocking, so you can stop it at any time.
- Added rear/brake lights, an obstacle warning beep, and a `STATUS` telemetry line for the dashboard.
- Commands sent without a newline are recognised after a 50 ms pause, so the app no longer has a 1 s delay.
- Default obstacle distance raised from 6 cm to 15 cm, so the car has room to stop at full speed.
- English comments.

### ESP8266 firmware
- Fixed: the radar could never start because nothing sent `RADAR_ON`. The dashboard now has RADAR ON/OFF buttons.
- New dashboard:
  - radar with a persistent sweep map;
  - status panel;
  - hold-to-drive pad with a dead-man stop;
  - speed slider, horn, lights and Auto/Manual buttons;
  - obstacle log.
- Removed the debug prints that were echoed back to the Uno.

## 1.0.0 (2025): School project
- Original EMSI *Projet de Fin de Module* version (see `docs/report.pdf`).
