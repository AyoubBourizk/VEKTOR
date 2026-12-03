// ===========================================================================
//  config.h - pins and compile-time constants for the Arduino Uno firmware.
//  Values that can be changed at run time live in settings (EEPROM), see
//  settings.ino and the SET:<key>=<value> command.
// ===========================================================================
#pragma once
#include <Arduino.h>

#define ROBOT_NAME "VEKTOR"

// ---------------------------------------------------------------------------
// Pins (see hardware/PINOUT.md)
// D3, D4, D5, D6, D7, D8, D11, D12 are used by the L293D motor shield.
// A4 / A5 are the I2C bus (MPU6050).
// Front LEDs are wired straight to 5 V (always on), they use no pin.
// ---------------------------------------------------------------------------
const uint8_t PIN_ESP_RX     = 2;   // Arduino RX  <- ESP8266 TX (direct)
const uint8_t PIN_ESP_TX     = 13;  // Arduino TX  -> ESP8266 RX (1k/2k divider!)
const uint8_t PIN_BUZZER     = 9;   // shield "SERVO_2" header signal pin
const uint8_t PIN_SERVO      = 10;  // shield "SERVO_1" header signal pin
const uint8_t PIN_TRIG       = A0;  // HC-SR04 TRIG
const uint8_t PIN_REAR_LEDS  = A1;  // 2 red rear / brake lights
const uint8_t PIN_ECHO       = A2;  // HC-SR04 ECHO
const uint8_t PIN_HEADLIGHTS = A3;  // 2 headlights (X / x)

// ---------------------------------------------------------------------------
// Serial links
// ---------------------------------------------------------------------------
const long BT_BAUD  = 9600;    // HC-05 default
const long ESP_BAUD = 19200;   // must match firmware/radar_esp8266/config.h

// ---------------------------------------------------------------------------
// Sonar / servo
// ---------------------------------------------------------------------------
const int      MAX_DISTANCE_CM     = 200;
const unsigned SONAR_INTERVAL_MS   = 40;    // HC-SR04 needs >= 29 ms between pings
const int      SERVO_CENTER        = 90;
const unsigned SERVO_SETTLE_MS     = 350;   // time for the servo to reach a look-around position
const uint8_t  RADAR_STEP_DEG      = 2;
const unsigned RADAR_STEP_MS       = 60;

// ---------------------------------------------------------------------------
// Motion
// ---------------------------------------------------------------------------
const uint8_t  SPEED_TABLE[10]     = {0, 125, 140, 155, 170, 185, 200, 215, 230, 255};
const unsigned RAMP_INTERVAL_MS    = 10;    // speed ramp update period
const unsigned JOYSTICK_TIMEOUT_MS = 500;   // joystick dead-man
const int      TURN_PWM            = 180;   // spin speed for precise / avoid turns
const unsigned TURN_MS_PER_DEG     = 5;     // timed turns when no gyro (tune for your car)
const int      TURN_OVERSHOOT_DEG  = 6;     // stop a bit early, the car keeps rolling
const int      AVOID_TURN_DEG      = 70;    // auto mode: turn this much toward free side
const float    HOLD_KP             = 6.0;   // heading-hold gain (PWM per degree)
const int      FOLLOW_LOST_CM      = 60;    // follow mode: target lost beyond this
const unsigned LINE_STALE_MS       = 1500;  // line mode: sensor data too old -> stop
const unsigned LINE_LOST_MS        = 700;   // line mode: search time before giving up

// ---------------------------------------------------------------------------
// Misc
// ---------------------------------------------------------------------------
const unsigned STATUS_INTERVAL_MS  = 200;   // telemetry to the ESP8266
const unsigned CMD_IDLE_TIMEOUT_MS = 50;    // end of a command without '\n'
const uint8_t  MPU_ADDR            = 0x68;  // MPU6050 (AD0 low)
