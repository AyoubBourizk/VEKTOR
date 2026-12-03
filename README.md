<p align="center"><img src="docs/images/banner.png" alt="VEKTOR robot car" width="100%"></p>

# VEKTOR: Bluetooth + Wi-Fi Robot Car (Arduino Uno + ESP8266)

**VEKTOR** is a 4WD robot car you drive from your phone over **Bluetooth** (buttons or voice) or from a **Wi-Fi dashboard** with a virtual joystick. It has six driving modes, a live ultrasonic **radar**, and gyro-assisted driving.

It started as an end-of-module project (*Projet de Fin de Module*) at **EMSI, École Marocaine des Sciences de l'Ingénieur**, 2024–2025, and was extended into v3.

<p align="center">
  <img src="docs/images/robot-front.jpg" width="49%" alt="Robot, front view">
  <img src="docs/images/robot-scene.jpg" width="49%" alt="Robot on the floor">
</p>

## Features

| | |
|---|---|
| 📱 **Bluetooth + voice** | Drive with the *Arduino Bluetooth Control* app: buttons, speed slider, horn, lights and voice commands. |
| 🕹️ **Wi-Fi dashboard** | Virtual joystick (proportional tank drive), D-pad, radar, telemetry and settings at `http://vektor.local`. |
| 🤖 **6 modes** | **Manual**, **Auto** (obstacle avoidance), **Follow-me**, **Patrol**, **Line follower** and **Radar**. |
| 🧭 **Gyro (MPU6050)** | Holds a straight line and makes precise turns (`TURN:90`, U-turns). It also drives the compass on the dashboard. |
| 📡 **Live radar** | The servo sweeps the HC-SR04 over 180° and the dashboard draws the map in real time. |
| 🎓 **Teach & replay** | Record a route with the joystick and the robot drives it again by itself. |
| 🚗 **Smooth driving** | Speed ramps: no jerky starts, and the brake lights come on when slowing down. |
| 🛡️ **Safety** | The car blocks forward moves near obstacles, stops if the joystick or Wi-Fi drops, and warns when the battery is low. |
| 📶 **ESP8266 extras** | WebSocket telemetry (10 Hz), OTA updates over Wi-Fi, mDNS (`vektor.local`), and an optional link to your home Wi-Fi. |
| 💾 **Saved settings** | Tune distances and speeds from the dashboard. Robot settings are stored in the Uno's EEPROM and Wi-Fi settings in ESP8266 flash. |

## Phone control: the *Arduino Bluetooth Control* app

<p align="center"><img src="docs/images/app-screens.png" width="85%" alt="Arduino Bluetooth Control: Device Control and Voice Terminal"></p>

We used **Arduino Bluetooth Control** (Android, by Broxcode). Pair the phone with the HC-05 (PIN `1234` or `0000`), open the app, pick the HC-05, then:

**Device Control** (arrows, speed slider, horn, lights). In the app's command settings, set:

| Button | Command when pressed | Command when released |
|---|---|---|
| ▲ | `F` | `S` |
| ▼ | `B` | `S` |
| ◀ | `L` | `S` |
| ▶ | `R` | `S` |
| Horn | `Y` | |
| Lights | `X` (on) / `x` (off) | |
| Speed slider | sends `0` … `9` | |

**Voice Terminal:** say any of the words in the [command table](#command-reference), for example *"forward"*, *"stop"*, *"speed 5"*, *"lights on"*, *"follow"* or *"patrol"*.

Single letters work with or without a newline, so other Bluetooth terminal apps work too.

## Wi-Fi dashboard

Join the robot's Wi-Fi network **`VEKTOR`** (default password `vektor2025`, **change it** in Settings). Most phones then pop up the dashboard by themselves (*Sign in to network*); otherwise open **http://192.168.4.1** (any address works, the robot answers every name), or **http://vektor.local** once it is on your home Wi-Fi.

- **Mode bar:** Manual, Auto, Follow, Patrol, Line, Radar.
- **Drive:** a joystick (hold and steer, release to stop) or a D-pad. Also speed, horn, lights, ⟲ 90°, 180°, 90° ⟳ and STOP.
- **Radar:** a persistent 180° map. Orange dots are objects; red dots are closer than 30 cm.
- **Telemetry:** distance chart for the last 30 s, gyro compass, left/right motor PWM bars, line sensors, battery.
- **Teach & replay:** ● REC, drive a route, ■ STOP, then ▶ PLAY.
- **Settings:** obstacle and follow distances, speeds, ramp, heading hold, servo/gyro orientation, Wi-Fi names and passwords, home Wi-Fi, and the `vektor.local` name.

If you add your **home Wi-Fi** in the settings, the robot joins it too: the dashboard shows its LAN IP, and you can flash it **over the air**.

## Design concept: a body shell

The current build shows all its wiring. This concept puts a body shell over it:
- **two side pods** hide the wire bundles and cover the tops of the front wheels;
- **a lowered centre hood** has a **turret ring** that the sensor stem drops into, so the HC-SR04 head sits above the pods and can still sweep the full **0–180°**;
- **a front bumper** frames the four headlights and hides the lower deck behind a grille.

<p align="center"><img src="docs/images/robot-before-after.jpg" width="95%" alt="Today vs concept shell"></p>

This is a design render, made by `tools/concept_shell.py` on top of the real photo.

## Hardware

| Part | Role |
|---|---|
| Arduino Uno R3 + L293D Motor Shield v1 | Main controller and drives the 4 DC motors |
| NodeMCU ESP8266 | Wi-Fi, dashboard, line sensors, battery monitor |
| HC-05 | Bluetooth link to the phone |
| HC-SR04 on an SG90 servo | Distance and radar |
| MPU6050 *(optional)* | Gyro: straight driving and precise turns |
| 3 × TCRT5000 *(optional)* | Line follower |
| Buzzer, 6 LEDs | Horn, headlights, front lights, rear/brake lights |
| 2 × 18650 Li-ion + switch | Power (7.4 V) |

- Full parts list with prices: [hardware/BOM.md](hardware/BOM.md)
- Pin-by-pin wiring: [hardware/PINOUT.md](hardware/PINOUT.md)

![Wiring diagram](hardware/wiring-diagram.svg)

## Getting started

1. **Install:**
   - [Arduino IDE 2](https://www.arduino.cc/en/software);
   - **esp8266** boards: in *Preferences → Additional boards manager URLs*, add `https://arduino.esp8266.com/stable/package_esp8266com_index.json`;
   - libraries: **Adafruit Motor Shield library** (v1, provides `AFMotor.h`), **NewPing**, **Servo** and **WebSockets** (by Markus Sattler).
2. **Uno:**
   1. Unplug the HC-05 TXD wire (D0).
   2. Open `firmware/robot_car_uno/robot_car_uno.ino` and upload with **Arduino Uno** selected.
   3. Plug the wire back in.
3. **NodeMCU:**
   1. Unplug its RX wire.
   2. Open `firmware/radar_esp8266/radar_esp8266.ino` and upload with **NodeMCU 1.0 (ESP-12E Module)** selected.
   3. Plug the wire back in.
4. **Power on with the robot standing still.** The gyro calibrates for about 1 s. You'll hear 2 beeps when the gyro is OK, or 1 beep without a gyro.
5. **Optional, OTA:** once the robot is on your home Wi-Fi, *Tools → Port* shows **vektor**, and you can flash the ESP8266 without a cable (the password is the robot's Wi-Fi password).

## Command reference

Every command works from the Bluetooth app, voice and the dashboard. Single letters are case-sensitive; words are not.

| Letter | Voice / text | Action |
|:---:|---|---|
| `F` `B` `L` `R` | forward, back, left, right | Drive / spin (manual) |
| `G` `H` `I` `J` | forward left, forward right, back left, back right | Curves (manual) |
| `S` | stop | Stop and return to manual mode |
| `0`…`9` | speed 0 … speed 9 | Speed level |
| `Y` | horn | Horn |
| `X` / `x` | lights on / lights off | Headlights |
| `M` | manual | Manual mode |
| `A` | auto | Obstacle avoidance |
| `W` | follow, follow me | Follow-me (keeps about 20 cm) |
| `P` | patrol | Patrol: straight lines, U-turn at obstacles |
| `N` | line, follow line | Line follower (needs IR sensors) |
| `Z` / `z` | radar on / radar off | Radar sweep |
| | `TURN:90`, `TURN:-45` | Precise turn (+ = left) |
| | `D:<left>,<right>` | Tank drive, −255…255 (joystick) |
| | `SET:obstacle=20`, `GET`, `DEFAULTS` | Settings |

Setting keys: `speed`, `obstacle`, `auto`, `follow`, `line`, `ramp`, `swap`, `hold` and `gyroflip`.

## How it works

```mermaid
flowchart LR
  Phone["📱 Phone<br/>Arduino Bluetooth Control"] -- Bluetooth --> HC05[HC-05]
  HC05 -- "UART 9600 (D0/D1)" --> UNO["Arduino Uno<br/>modes · ramps · gyro · EEPROM"]
  Browser["💻 Browser<br/>dashboard"] -- "Wi-Fi: HTTP + WebSocket" --> ESP["NodeMCU ESP8266<br/>AP/STA · captive portal · OTA · teach"]
  ESP <-- "SoftwareSerial 19200 (D2/D13)" --> UNO
  IR["3× IR line sensors"] --> ESP
  BAT["Battery (A0)"] --> ESP
  UNO --> SHIELD["L293D shield → 4 motors"]
  UNO --> SONAR["Servo + HC-SR04"]
  IMU["MPU6050 (I2C)"] --> UNO
  UNO --> LIGHTS["Lights + buzzer"]
```

The Uno handles everything real-time: motors, sensors, modes and safety. The ESP8266 hosts the dashboard, reads the extra sensors and relays commands.

| Direction | Line | Meaning |
|---|---|---|
| Uno → ESP | `STATUS:<mode>,<speed>,<cm>,<lights>,<yaw>,<pwmL>,<pwmR>,<imu>,<obstacle>` | Every 200 ms |
| Uno → ESP | `RADAR:<angle>,<cm>` | Radar mode |
| Uno → ESP | `SETTINGS:key=value,…` | Reply to `GET` / `SET` |
| ESP → Uno | any command above, `LINE:<mask>`, `LOWBAT` | Commands and sensors |

### Reliable Wi-Fi → robot link

The Uno listens to the ESP8266 on SoftwareSerial, which is **half-duplex**: any byte that arrives while the Uno is sending telemetry is lost or garbled. In the original design, roughly 1 command in 10 was silently dropped, and in radar mode 1 in 4. So the link has a small protocol:

| Direction | Line | Meaning |
|---|---|---|
| ESP → Uno | `#<seq>:<cmd>*<XX>` | Important command. `XX` = XOR checksum. The Uno replies `ACK:<seq>`. If no ACK arrives, the ESP resends after 40–70 ms (random jitter), up to 15 times, and duplicates are ignored. |
| ESP → Uno | `D:<l>,<r>*<XX>` | Joystick stream. A fresh one follows every 100 ms, so it is never resent. |
| Uno → ESP | `ACK:<seq>` | Acknowledgement |

Lines with a bad checksum are dropped and counted. The dashboard header shows the live round-trip time and the number of lost commands, and **TEST LINK** sends 15 acknowledged pings.

A timing simulation of the link at 19200 baud, with the Uno's real telemetry rates, gives these delivery rates:

| | Before | Now |
|---|---|---|
| Normal driving | ~89.5% | **100%** |
| Radar mode (busiest) | ~74.6% | **99.99%** |

### Firmware layout

```
firmware/robot_car_uno/   config.h · robot_car_uno.ino · motors.ino · imu.ino
                          modes.ino · commands.ino · settings.ino
firmware/radar_esp8266/   config.h · radar_esp8266.ino · web_page.h (dashboard)
tools/                    enhance_photos.py · concept_shell.py (README images)
```

## Troubleshooting

| Problem | Fix |
|---|---|
| Upload to the Uno fails | Disconnect the HC-05 TXD from D0 while uploading. |
| Dashboard shows **NO ROBOT** | Check D2/D13, the divider and the common GND. Both firmwares must use **19200** baud. |
| Car drifts when driving straight | Add the MPU6050. If it steers the wrong way, enable *Gyro mounted upside down*. |
| Turns are too short or too long without a gyro | Tune `TURN_MS_PER_DEG` in `config.h`. |
| Avoids toward the wrong side / radar mirrored | Enable *Servo mounted reversed*. |
| Line mode stops right away | Check the IR modules (the LEDs on them should react to the line) or tick *Invert line sensors*. |
| `vektor.local` doesn't open | Some Android versions don't support mDNS. Use `192.168.4.1` instead. |
| Dashboard opens but the robot doesn't react | Press **TEST LINK** (Settings card). 15/15 = the Wi-Fi → Uno link is fine; lost pings = check D2/D13, the 1k/2k divider and the common GND. |
| Phone keeps dropping the robot network | Turn off mobile data, or answer *Stay connected* when Android says the network has no internet. |
| Robot jerks or resets when starting | Lower `ramp` in the settings, or charge the batteries. |

## Roadmap

- Wheel encoders for odometry, and maze solving (wall following)
- A custom mobile app with live telemetry
- ESP8266 deep sleep to save battery
- 3D-printable version of the concept shell

## Project history

See [CHANGELOG.md](CHANGELOG.md). The original 2025 report and slides (in French) are in [`docs/`](docs/).

## Team

**Ayoub Bourizk** · **Salaheddine Rhandour** · **Yassine Ammor** · **Mehdi Sedki**

Supervisor: **Mr. Omar Bouazizi**, EMSI, academic year 2024–2025.

## License

[MIT](LICENSE)
