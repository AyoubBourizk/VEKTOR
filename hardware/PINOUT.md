# Pinout (v3)

This pin map is the reference for both firmwares (`firmware/robot_car_uno/config.h`,
`firmware/radar_esp8266/config.h`) and for [`wiring-diagram.svg`](wiring-diagram.svg).

![Wiring diagram](wiring-diagram.svg)

## Arduino Uno + L293D Motor Shield v1

| Arduino pin | Connected to | Notes |
|---|---|---|
| D0 (RX) | HC-05 **TXD** | Hardware serial, 9600 baud. Unplug while uploading. |
| D1 (TX) | HC-05 **RXD** | Through a 1 kΩ / 2 kΩ divider (5 V → 3.3 V). |
| D2 | NodeMCU **TX** | SoftwareSerial RX, 19200 baud, direct wire. |
| D13 | NodeMCU **RX** | SoftwareSerial TX, through a 1 kΩ / 2 kΩ divider. |
| D9 | Buzzer + | Signal pin of the shield's `SERVO_2` header. |
| D10 | Servo SG90 signal | The shield's `SERVO_1` header. |
| A0 | HC-SR04 TRIG | |
| A1 | Rear / brake lights ×2 (red) | 180 Ω per LED. |
| A2 | HC-SR04 ECHO | |
| A3 | Headlights ×2 | `X` = on, `x` = off. 180 Ω per LED. |
| A4 (SDA) | MPU6050 SDA | Optional gyro (GY-521 board, 5 V OK). |
| A5 (SCL) | MPU6050 SCL | |
| 5 V | Front LEDs ×2 | 5 V → 180 Ω → LED → GND, always on with the power switch. |
| M1 / M2 / M3 / M4 | Motors FR / FL / BL / BR | Shield terminals. |
| EXT_PWR | 2 × 18650 (7.4 V) via switch | PWR jumper on → the Uno is powered by the shield. |

> **Reserved:** the motor shield uses **D3, D4, D5, D6, D7, D8, D11, D12**, and
> A4/A5 are the I2C bus. Every Uno pin is now in use.

## NodeMCU ESP8266

| NodeMCU pin | Connected to | Notes |
|---|---|---|
| TX (GPIO1) | Uno D2 | |
| RX (GPIO3) | Uno D13 via 1 kΩ / 2 kΩ divider | Unplug while flashing over USB. |
| D5 (GPIO14) | IR sensor **left** DO | Optional, 3 × TCRT5000 modules at 3.3 V. |
| D6 (GPIO12) | IR sensor **centre** DO | |
| D7 (GPIO13) | IR sensor **right** DO | |
| A0 | Batt+ through a **560 kΩ** resistor | Optional. With the board's 220k/100k divider this reads up to ~8.8 V. |
| Vin | 5 V | |
| 3V3 | IR sensors VCC | |
| GND | Common GND | |

IR modules: mount them under the front bumper, about 1 cm above the floor, about 2 cm apart. Their DO pin should be **HIGH over a black line**. If yours are the other way round, tick *Invert line sensors* in the dashboard settings.

## Power

- 2 × 18650 Li-ion in series (7.4 V nominal, 8.4 V full) → switch → shield `EXT_PWR`.
- The 5 V rail feeds the HC-05, HC-SR04, servo, MPU6050, NodeMCU `Vin` and the front LEDs.
- **All grounds are common.**
- Keep the robot still for about 1 s after power-on while the gyro calibrates. You'll hear two beeps when it's ready with the gyro, or one beep without it.
