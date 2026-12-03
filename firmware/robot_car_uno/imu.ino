// ===========================================================================
//  imu.ino - MPU6050 gyro (GY-521) on I2C (A4 = SDA, A5 = SCL).
//  Only the Z gyro is used: it is integrated into a yaw angle for heading
//  hold and precise turns. Raw register access, no extra library needed.
//  Optional: if no MPU6050 answers at boot, imuOk stays false.
// ===========================================================================

void mpuWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

int16_t mpuReadGyroZ() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x47);                       // GYRO_ZOUT_H
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)2) != 2) return 0;
  int16_t hi = Wire.read();
  int16_t lo = Wire.read();
  return (hi << 8) | lo;
}

bool imuBegin() {
  Wire.begin();
  Wire.setWireTimeout(3000, true);        // never hang if the bus is not wired
  Wire.beginTransmission(MPU_ADDR);
  if (Wire.endTransmission() != 0) return false;

  mpuWrite(0x6B, 0x00);   // PWR_MGMT_1: wake up
  mpuWrite(0x1A, 0x03);   // CONFIG: DLPF ~44 Hz
  mpuWrite(0x1B, 0x00);   // GYRO_CONFIG: +/-250 deg/s (131 LSB per deg/s)
  delay(100);

  // Bias calibration: the robot must not move for ~1 s.
  long sum = 0;
  const int samples = 300;
  for (int i = 0; i < samples; i++) {
    sum += mpuReadGyroZ();
    delay(3);
  }
  gyroBiasZ = (float)sum / samples;
  yawDeg = 0;
  lastImuUs = micros();
  return true;
}

void imuUpdate() {
  if (!imuOk) return;
  unsigned long now = micros();
  float dt = (now - lastImuUs) / 1000000.0;
  lastImuUs = now;
  if (dt > 0.2) return;                    // skip gaps (blocking scans etc.)
  float rate = (mpuReadGyroZ() - gyroBiasZ) / 131.0;   // deg/s
  if (fabs(rate) < 0.6) rate = 0;          // dead band against drift
  yawDeg += (cfg.gyroFlip ? -rate : rate) * dt;
}
