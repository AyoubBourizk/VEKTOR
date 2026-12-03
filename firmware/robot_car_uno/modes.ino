// ===========================================================================
//  modes.ino - driving modes. Each *Step() runs once per loop() and must not
//  block for long (except the short look-around scans).
// ===========================================================================

void enterMode(Mode m) {
  stopNow();
  obstacleDetected = false;
  if (mode == MODE_RADAR && m != MODE_RADAR) sonarServo.write(SERVO_CENTER);
  mode = m;

  switch (m) {
    case MODE_RADAR:
      radarAngle = servoLeft() < servoRight() ? 0 : 180;
      radarDir   = 1;
      sonarServo.write(radarAngle);
      reply(F("Radar mode"));
      break;
    case MODE_AUTO:   sonarServo.write(SERVO_CENTER); reply(F("Automatic mode")); break;
    case MODE_FOLLOW: sonarServo.write(SERVO_CENTER); reply(F("Follow-me mode")); break;
    case MODE_PATROL: sonarServo.write(SERVO_CENTER); reply(F("Patrol mode"));    break;
    case MODE_LINE:
      sonarServo.write(SERVO_CENTER);
      reply(lineMask < 0 ? F("Line mode (no line sensor data yet!)") : F("Line mode"));
      break;
    default: reply(F("Manual mode")); break;
  }
}

// Look left and right with the servo; returns +1 if left is clearer, -1 if
// right is clearer, 0 if the scan was interrupted by a new command.
// The waits keep listening to Bluetooth and Wi-Fi (no deaf periods).
int lookAround() {
  sonarServo.write(servoLeft());
  if (!waitListening(SERVO_SETTLE_MS * 2)) return 0;   // centre -> side is 90 deg
  int leftDistance = measureDistance();
  sonarServo.write(servoRight());
  if (!waitListening(SERVO_SETTLE_MS * 3)) return 0;   // side -> side is 180 deg
  int rightDistance = measureDistance();
  sonarServo.write(SERVO_CENTER);
  if (!waitListening(SERVO_SETTLE_MS * 2)) return 0;
  return leftDistance > rightDistance ? 1 : -1;
}

// --- Manual: obstacle protection + joystick dead-man -------------------------
void manualStep() {
  if (joystickActive && millis() - lastJoystickMs > JOYSTICK_TIMEOUT_MS) {
    stopNow();   // the web page stopped sending joystick updates
  }

  int d = currentDistance();
  if (d >= cfg.obstacleCm) {
    obstacleDetected = false;
    return;
  }
  if (!obstacleDetected) {
    obstacleDetected = true;
    if (isMovingForward()) {
      stopNow();
      beep(1, 60);
    }
  }
}

// --- Auto: drive forward, avoid obstacles --------------------------------
void autoStep() {
  if (currentDistance() >= cfg.obstacleCm) {
    obstacleDetected = false;
    setDrive(cfg.autoSpeed, cfg.autoSpeed);
    return;
  }
  obstacleDetected = true;
  stopNow();
  updateRearLights();
  beep(1, 60);
  int side = lookAround();
  if (side == 0 || mode != MODE_AUTO) {   // interrupted (e.g. STOP / MANUAL)
    sonarServo.write(SERVO_CENTER);
    return;
  }
  startTurn(side * AVOID_TURN_DEG);
}

// --- Follow-me: keep cfg.followCm from the object in front -------------------
void followStep() {
  int d = currentDistance();
  obstacleDetected = false;
  if (d > FOLLOW_LOST_CM) {           // nothing to follow
    setDrive(0, 0);
    return;
  }
  int err = d - cfg.followCm;         // + = too far, - = too close
  if (abs(err) <= 3) {
    setDrive(0, 0);
    return;
  }
  int pwm = constrain(abs(err) * 12, 90, 200);
  if (err > 0) setDrive(pwm, pwm);
  else         setDrive(-pwm, -pwm);
}

// --- Patrol: straight lines (gyro heading hold), U-turn at obstacles ---------
void patrolStep() {
  if (currentDistance() < cfg.obstacleCm) {
    obstacleDetected = true;
    stopNow();
    beep(1, 60);
    startTurn(180);
    return;
  }
  obstacleDetected = false;
  setDrive(cfg.autoSpeed, cfg.autoSpeed);
}

// --- Line follower (3 IR sensors read by the ESP8266) -----------------------
void lineStep() {
  if (lineMask < 0 || millis() - lastLineMs > LINE_STALE_MS) {
    setDrive(0, 0);                   // no fresh sensor data
    return;
  }
  if (currentDistance() < cfg.obstacleCm) {
    obstacleDetected = true;
    stopNow();
    return;
  }
  obstacleDetected = false;

  int  s = cfg.lineSpeed;
  bool L = lineMask & 4, C = lineMask & 2, R = lineMask & 1;

  if (L || C || R) lineLostSince = 0;

  if ((C && !L && !R) || (L && C && R) || (L && R && !C)) {
    setDrive(s, s);                                     // on the line
  } else if (L && C) { setDrive(s / 4, s);  lastLineDir = 1;  }
  else if (L)        { setDrive(-s / 2, s); lastLineDir = 1;  }
  else if (R && C)   { setDrive(s, s / 4);  lastLineDir = -1; }
  else if (R)        { setDrive(s, -s / 2); lastLineDir = -1; }
  else {                                                // line lost: search
    if (!lineLostSince) lineLostSince = millis();
    if (millis() - lineLostSince > LINE_LOST_MS) {
      stopNow();
      return;
    }
    if (lastLineDir > 0) setDrive(-s / 2, s);
    else                 setDrive(s, -s / 2);
  }
}

// --- Radar: one non-blocking servo step, data sent to the ESP8266 -----------
void radarStep() {
  if (millis() - lastRadarMs < RADAR_STEP_MS) return;
  lastRadarMs = millis();

  sonarServo.write(radarAngle);
  int d = measureDistance();
  // Report the angle as seen from the robot: 0 = right, 180 = left.
  int shown = cfg.servoSwap ? 180 - radarAngle : radarAngle;
  espSerial.print(F("RADAR:"));
  espSerial.print(shown);
  espSerial.print(',');
  espSerial.println(d);

  radarAngle += radarDir * RADAR_STEP_DEG;
  if (radarAngle >= 180) { radarAngle = 180; radarDir = -1; }
  if (radarAngle <= 0)   { radarAngle = 0;   radarDir = 1; }
}
