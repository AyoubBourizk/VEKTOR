/*
  Bluetooth robot car - Arduino Uno firmware (v3)
  ------------------------------------------------
  Hardware : Arduino Uno + Adafruit Motor Shield v1 (L293D, AFMotor library),
             4 DC motors, HC-SR04 on an SG90 servo, HC-05 Bluetooth, buzzer,
             headlights + rear/brake lights, optional MPU6050 gyro,
             NodeMCU ESP8266 (Wi-Fi dashboard, IR line sensors, battery).

  Modes    : Manual (Bluetooth app / voice / web joystick), Auto (obstacle
             avoidance), Follow-me, Patrol, Line follower, Radar.

  Tabs     : config.h    pins and constants
             motors.ino  smooth speed ramps, tank drive, heading hold, turns
             imu.ino     MPU6050 gyro (raw I2C, no library)
             settings.ino EEPROM settings (SET / GET commands)
             modes.ino   driving modes
             commands.ino command parser (letters, voice words, SET/TURN/D:)

  Wiring   : hardware/PINOUT.md and hardware/wiring-diagram.svg
  Upload   : unplug the HC-05 TXD wire (D0) while uploading.
*/

#include <AFMotor.h>
#include <Servo.h>
#include <NewPing.h>
#include <SoftwareSerial.h>
#include <Wire.h>
#include <EEPROM.h>
#include "config.h"

// ---------------------------------------------------------------------------
// Hardware objects
// ---------------------------------------------------------------------------
AF_DCMotor motorFR(1);  // front right -> shield M1
AF_DCMotor motorFL(2);  // front left  -> shield M2
AF_DCMotor motorBL(3);  // back left   -> shield M3
AF_DCMotor motorBR(4);  // back right  -> shield M4

SoftwareSerial espSerial(PIN_ESP_RX, PIN_ESP_TX);  // (RX, TX)
Servo          sonarServo;
NewPing        sonar(PIN_TRIG, PIN_ECHO, MAX_DISTANCE_CM);

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------
enum Mode : char {
  MODE_MANUAL = 'M',
  MODE_AUTO   = 'A',
  MODE_RADAR  = 'R',
  MODE_FOLLOW = 'W',
  MODE_PATROL = 'P',
  MODE_LINE   = 'N'
};

// Persistent settings (EEPROM). Change with SET:<key>=<value>.
struct Settings {
  uint8_t magic;        // SETTINGS_MAGIC when valid
  uint8_t speedLevel;   // 0..9 default manual speed
  uint8_t obstacleCm;   // stop / avoid distance
  uint8_t autoSpeed;    // PWM in auto & patrol
  uint8_t followCm;     // follow-me distance
  uint8_t lineSpeed;    // PWM in line mode
  uint8_t rampStep;     // PWM change per 10 ms (255 = no ramp)
  uint8_t servoSwap;    // 1 = servo mounted the other way
  uint8_t headingHold;  // 1 = use the gyro to drive straight
  uint8_t gyroFlip;     // 1 = gyro mounted upside down
};
const uint8_t SETTINGS_MAGIC = 0xB3;
Settings cfg;

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
Mode mode            = MODE_MANUAL;
bool headlightsOn    = false;
bool obstacleDetected = false;

// sonar
int           lastDistance = MAX_DISTANCE_CM;
unsigned long lastPingMs   = 0;

// motors (signed PWM per side, -255..255)
int  targetL = 0, targetR = 0;   // requested
int  curL = 0, curR = 0;         // ramped value actually driven
int  outL = 9999, outR = 9999;   // last value written to the shield
unsigned long lastRampMs = 0;

// heading hold
bool  holdActive = false;
float holdYaw    = 0;

// precise turn
bool          turnActive   = false;
int           turnDeg      = 0;
float         turnStartYaw = 0;
unsigned long turnStartMs  = 0;
unsigned long turnTimeoutMs = 0;

// gyro
bool          imuOk     = false;
float         yawDeg    = 0;
float         gyroBiasZ = 0;
unsigned long lastImuUs = 0;

// joystick (D:<left>,<right>)
bool          joystickActive = false;
unsigned long lastJoystickMs = 0;

// line sensors (bit2 = left, bit1 = centre, bit0 = right), -1 = no data yet
int8_t        lineMask      = -1;
unsigned long lastLineMs    = 0;
unsigned long lineLostSince = 0;
int8_t        lastLineDir   = 1;   // +1 left, -1 right

// radar
int           radarAngle  = 0;
int           radarDir    = 1;
unsigned long lastRadarMs = 0;

unsigned long lastStatusMs = 0;

// serial line buffers
String        btBuffer, espBuffer;
unsigned long btLastCharMs = 0, espLastCharMs = 0;

// ESP8266 link: sequence number of the last reliable command executed
int           lastEspSeq = -1;
unsigned      espFrameErrors = 0;

// ---------------------------------------------------------------------------
// Small helpers used everywhere
// ---------------------------------------------------------------------------
int servoLeft()  { return cfg.servoSwap ? 180 : 0; }
int servoRight() { return cfg.servoSwap ? 0 : 180; }

void reply(const String &msg) { Serial.println(msg); }           // to the phone
void replyBoth(const String &msg) { Serial.println(msg); espSerial.println(msg); }

void setHeadlights(bool on) {
  headlightsOn = on;
  digitalWrite(PIN_HEADLIGHTS, on ? HIGH : LOW);
}

// Rear lights: reversing, braking or blocked by an obstacle.
void updateRearLights() {
  bool on = isReversing() || isBraking() || obstacleDetected;
  digitalWrite(PIN_REAR_LEDS, on ? HIGH : LOW);
}

// ---------------------------------------------------------------------------
// Non-blocking buzzer: a pattern of on/off durations played from loop(),
// so the robot keeps listening to commands while it beeps.
// ---------------------------------------------------------------------------
uint16_t      buzPattern[8];
uint8_t       buzLen = 0, buzIdx = 0;
unsigned long buzStepMs = 0;

void playPattern(const uint16_t *steps, uint8_t len) {
  buzLen = min(len, (uint8_t)8);
  for (uint8_t i = 0; i < buzLen; i++) buzPattern[i] = steps[i];
  buzIdx = 0;
  buzStepMs = millis();
  digitalWrite(PIN_BUZZER, buzLen ? HIGH : LOW);
}

void updateBuzzer() {
  if (buzIdx >= buzLen) return;
  if (millis() - buzStepMs < buzPattern[buzIdx]) return;
  buzIdx++;
  buzStepMs = millis();
  digitalWrite(PIN_BUZZER, (buzIdx < buzLen && buzIdx % 2 == 0) ? HIGH : LOW);
}

void horn() {
  const uint16_t p[] = {200, 80, 300};
  playPattern(p, 3);
}

void beep(uint8_t count, uint16_t ms) {
  uint16_t p[8];
  uint8_t n = 0;
  for (uint8_t i = 0; i < count && n < 7; i++) {
    if (i) p[n++] = ms;   // pause
    p[n++] = ms;          // tone
  }
  playPattern(p, n);
}

// Wait without going deaf: keeps reading both serial links, the gyro and the
// buzzer. Returns false if the mode changed meanwhile (e.g. STOP received).
bool waitListening(unsigned long ms) {
  Mode startMode = mode;
  unsigned long start = millis();
  while (millis() - start < ms) {
    pollStream(Serial, btBuffer, btLastCharMs, true);
    pollStream(espSerial, espBuffer, espLastCharMs, false);
    imuUpdate();
    updateBuzzer();
    if (mode != startMode) return false;
  }
  return true;
}

// Distance in cm; "nothing in range" is reported as MAX_DISTANCE_CM.
int measureDistance() {
  int d = sonar.ping_cm();
  if (d == 0) d = MAX_DISTANCE_CM;
  lastDistance = d;
  lastPingMs = millis();
  return d;
}

// Rate-limited distance for the main loop.
int currentDistance() {
  if (millis() - lastPingMs >= SONAR_INTERVAL_MS) measureDistance();
  return lastDistance;
}

// Telemetry for the dashboard:
// STATUS:<mode>,<speed>,<cm>,<lights>,<yaw>,<pwmL>,<pwmR>,<imu>,<obstacle>,<frameErrors>
void sendStatus() {
  if (millis() - lastStatusMs < STATUS_INTERVAL_MS) return;
  lastStatusMs = millis();
  espSerial.print(F("STATUS:"));
  espSerial.print((char)mode);              espSerial.print(',');
  espSerial.print(cfg.speedLevel);          espSerial.print(',');
  espSerial.print(lastDistance);            espSerial.print(',');
  espSerial.print(headlightsOn ? 1 : 0);    espSerial.print(',');
  espSerial.print((int)yawDeg);             espSerial.print(',');
  espSerial.print(curL);                    espSerial.print(',');
  espSerial.print(curR);                    espSerial.print(',');
  espSerial.print(imuOk ? 1 : 0);           espSerial.print(',');
  espSerial.print(obstacleDetected ? 1 : 0); espSerial.print(',');
  espSerial.println(espFrameErrors);
}

// ---------------------------------------------------------------------------
// Arduino entry points
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(BT_BAUD);
  espSerial.begin(ESP_BAUD);
  btBuffer.reserve(40);
  espBuffer.reserve(40);

  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_HEADLIGHTS, OUTPUT);
  pinMode(PIN_REAR_LEDS, OUTPUT);
  setHeadlights(false);
  digitalWrite(PIN_REAR_LEDS, LOW);

  loadSettings();

  sonarServo.attach(PIN_SERVO);
  sonarServo.write(SERVO_CENTER);

  stopNow();

  imuOk = imuBegin();   // the car must stand still during gyro calibration

  beep(imuOk ? 2 : 1, 60);
  reply(imuOk ? F(ROBOT_NAME " ready (gyro OK)") : F(ROBOT_NAME " ready (no gyro)"));
}

void loop() {
  pollStream(Serial, btBuffer, btLastCharMs, true);       // Bluetooth app
  pollStream(espSerial, espBuffer, espLastCharMs, false);  // ESP8266 dashboard

  imuUpdate();

  if (turnActive) {
    updateTurn();
  } else {
    switch (mode) {
      case MODE_AUTO:   autoStep();    break;
      case MODE_RADAR:  radarStep();   break;
      case MODE_FOLLOW: followStep();  break;
      case MODE_PATROL: patrolStep();  break;
      case MODE_LINE:   lineStep();    break;
      default:          manualStep();  break;
    }
  }

  updateMotors();
  updateRearLights();
  updateBuzzer();
  sendStatus();
}
