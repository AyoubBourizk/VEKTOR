// ===========================================================================
//  motors.ino - tank drive with smooth speed ramps, heading hold and turns.
//  Each side (left = FL+BL, right = FR+BR) gets a signed PWM in -255..255.
// ===========================================================================

int levelPwm() { return SPEED_TABLE[cfg.speedLevel]; }

void applySide(AF_DCMotor &front, AF_DCMotor &back, int pwm) {
  uint8_t speed = (uint8_t)min(abs(pwm), 255);
  uint8_t dir   = pwm > 0 ? FORWARD : (pwm < 0 ? BACKWARD : RELEASE);
  front.setSpeed(speed);
  back.setSpeed(speed);
  front.run(dir);
  back.run(dir);
}

// Write curL / curR to the shield, with gyro heading correction when driving straight.
void outputMotors() {
  int l = curL, r = curR;
  if (holdActive && imuOk && cfg.headingHold && curL > 0 && curR > 0) {
    float err  = yawDeg - holdYaw;                 // + = drifted left
    int   corr = constrain((int)(err * HOLD_KP), -60, 60);
    l = constrain(l + corr, 0, 255);
    r = constrain(r - corr, 0, 255);
  }
  if (l != outL) { applySide(motorFL, motorBL, l); outL = l; }
  if (r != outR) { applySide(motorFR, motorBR, r); outR = r; }
}

// Request a speed for each side; the ramp in updateMotors() gets there smoothly.
void setDrive(int left, int right) {
  turnActive = false;
  targetL = constrain(left, -255, 255);
  targetR = constrain(right, -255, 255);
  bool straight = targetL > 0 && targetL == targetR;
  if (straight && !holdActive) {   // remember the heading when a straight run starts
    holdActive = true;
    holdYaw = yawDeg;
  }
  if (!straight) holdActive = false;
}

// Immediate stop (no ramp): used for obstacles and the STOP command.
void stopNow() {
  turnActive = false;
  holdActive = false;
  joystickActive = false;
  targetL = targetR = curL = curR = 0;
  outputMotors();
}

int stepToward(int cur, int target, int step) {
  if (cur < target) return min(cur + step, target);
  if (cur > target) return max(cur - step, target);
  return cur;
}

void updateMotors() {
  if (millis() - lastRampMs < RAMP_INTERVAL_MS) return;
  lastRampMs = millis();
  curL = stepToward(curL, targetL, cfg.rampStep);
  curR = stepToward(curR, targetR, cfg.rampStep);
  outputMotors();
}

bool isMovingForward() { return targetL > 0 && targetR > 0; }
bool isReversing()     { return curL < 0 && curR < 0; }
bool isBraking()       { return abs(targetL) < abs(curL) || abs(targetR) < abs(curR); }

// ---------------------------------------------------------------------------
// Precise turns: deg > 0 = left (counter-clockwise), deg < 0 = right.
// With the gyro the car turns until the yaw changed by |deg|; without it the
// turn is timed (TURN_MS_PER_DEG, tune it for your car).
// ---------------------------------------------------------------------------
void startTurn(int deg) {
  if (deg == 0) return;
  holdActive   = false;
  turnActive   = true;
  turnDeg      = deg;
  turnStartYaw = yawDeg;
  turnStartMs  = millis();
  turnTimeoutMs = imuOk ? 4000UL : (unsigned long)abs(deg) * TURN_MS_PER_DEG;
  int s = deg > 0 ? 1 : -1;
  targetL = curL = -s * TURN_PWM;
  targetR = curR =  s * TURN_PWM;
  outputMotors();
}

// Returns true when a turn has just finished.
bool updateTurn() {
  if (!turnActive) return false;
  unsigned long elapsed = millis() - turnStartMs;
  bool done;
  if (imuOk) {
    done = fabs(yawDeg - turnStartYaw) >= abs(turnDeg) - TURN_OVERSHOOT_DEG || elapsed > turnTimeoutMs;
  } else {
    done = elapsed >= turnTimeoutMs;
  }
  if (done) {
    stopNow();
    return true;
  }
  return false;
}
