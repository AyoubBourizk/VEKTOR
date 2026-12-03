// ===========================================================================
//  settings.ino - persistent settings in EEPROM.
//    SET:<key>=<value>   change + save      (e.g. SET:obstacle=20)
//    GET                 print all settings (SETTINGS:key=value,...)
//    DEFAULTS            restore factory values
// ===========================================================================

void defaultSettings() {
  cfg.magic       = SETTINGS_MAGIC;
  cfg.speedLevel  = 9;
  cfg.obstacleCm  = 15;
  cfg.autoSpeed   = 150;
  cfg.followCm    = 20;
  cfg.lineSpeed   = 120;
  cfg.rampStep    = 15;
  cfg.servoSwap   = 0;
  cfg.headingHold = 1;
  cfg.gyroFlip    = 0;
}

void loadSettings() {
  EEPROM.get(0, cfg);
  if (cfg.magic != SETTINGS_MAGIC) {
    defaultSettings();
    saveSettings();
  }
}

void saveSettings() { EEPROM.put(0, cfg); }   // put() only rewrites changed bytes

// Returns false for an unknown key.
bool applySetting(String key, long v) {
  key.toLowerCase();
  if      (key == "speed")    cfg.speedLevel  = constrain(v, 0, 9);
  else if (key == "obstacle") cfg.obstacleCm  = constrain(v, 5, 100);
  else if (key == "auto")     cfg.autoSpeed   = constrain(v, 60, 255);
  else if (key == "follow")   cfg.followCm    = constrain(v, 10, 50);
  else if (key == "line")     cfg.lineSpeed   = constrain(v, 60, 255);
  else if (key == "ramp")     cfg.rampStep    = constrain(v, 1, 255);
  else if (key == "swap")     cfg.servoSwap   = v ? 1 : 0;
  else if (key == "hold")     cfg.headingHold = v ? 1 : 0;
  else if (key == "gyroflip") cfg.gyroFlip    = v ? 1 : 0;
  else return false;
  saveSettings();
  return true;
}

void printSettings() {
  String s = F("SETTINGS:speed=");
  s += cfg.speedLevel;
  s += F(",obstacle="); s += cfg.obstacleCm;
  s += F(",auto=");     s += cfg.autoSpeed;
  s += F(",follow=");   s += cfg.followCm;
  s += F(",line=");     s += cfg.lineSpeed;
  s += F(",ramp=");     s += cfg.rampStep;
  s += F(",swap=");     s += cfg.servoSwap;
  s += F(",hold=");     s += cfg.headingHold;
  s += F(",gyroflip="); s += cfg.gyroFlip;
  s += F(",imu=");      s += imuOk ? 1 : 0;
  replyBoth(s);
}
