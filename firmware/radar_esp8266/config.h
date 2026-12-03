// ===========================================================================
//  config.h - ESP8266 (NodeMCU) constants. Wi-Fi names / passwords are only
//  defaults: change them from the dashboard (Settings) and they are saved in
//  flash (LittleFS, /config.txt).
// ===========================================================================
#pragma once
#include <Arduino.h>

// Defaults (first boot, or after a flash erase)
#define ROBOT_NAME        "VEKTOR"
#define DEFAULT_AP_SSID   "VEKTOR"
#define DEFAULT_AP_PASS   "vektor2025"      // >= 8 characters. CHANGE IT.
#define DEFAULT_HOSTNAME  "vektor"          // -> http://vektor.local + OTA name

// Serial link with the Uno (must match firmware/robot_car_uno/config.h)
const long LINK_BAUD = 19200;

// Optional sensors on the NodeMCU
const uint8_t PIN_IR_LEFT   = D5;   // GPIO14, TCRT5000 module DO
const uint8_t PIN_IR_CENTER = D6;   // GPIO12
const uint8_t PIN_IR_RIGHT  = D7;   // GPIO13
// Battery: Batt+ -> 560k -> A0 (the NodeMCU board adds 220k/100k): ~8.8 V full scale
const float   BATTERY_FULL_SCALE_MV = 8800.0;
const int     BATTERY_MIN_RAW       = 40;     // below this: not wired -> report 0
const int     LOW_BATTERY_MV        = 6600;   // 2S Li-ion ~3.3 V per cell

// Timing
const unsigned long LINK_TIMEOUT_MS      = 1500;  // no STATUS -> link lost
const unsigned long RADAR_TIMEOUT_MS     = 1500;
const unsigned long PAD_DEADMAN_MS       = 800;   // D-pad: stop if repeats stop
const unsigned long BROADCAST_MS         = 100;   // WebSocket telemetry (10 Hz)
const unsigned long LINE_SAMPLE_MS       = 10;
const unsigned long LINE_HEARTBEAT_MS    = 300;
const unsigned long BATTERY_SAMPLE_MS    = 500;
const unsigned long LOWBAT_REPEAT_MS     = 60000;

// Link reliability (see linkTxLoop in radar_esp8266.ino)
// Resend after LINK_RETRY_MS + random(0..LINK_RETRY_JITTER_MS): the jitter keeps
// resends from locking in step with the Uno's periodic telemetry (radar = 60 ms).
const unsigned long LINK_RETRY_MS        = 40;
const unsigned long LINK_RETRY_JITTER_MS = 30;
const uint8_t       LINK_MAX_TRIES       = 15;    // ~0.8 s before a command counts as lost
const unsigned long LINK_PING_MS         = 2000;  // keep-alive ping

// Teach mode (record / replay of dashboard drive commands)
const int TEACH_MAX_STEPS = 400;
const int TEACH_CMD_LEN   = 14;
