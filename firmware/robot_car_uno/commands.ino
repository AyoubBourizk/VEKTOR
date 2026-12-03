// ===========================================================================
//  commands.ino - one parser for every source (Bluetooth app, voice, web).
//
//  Single letters (case-sensitive: X = lights on, x = lights off):
//    F B L R G H I J  move       S stop        0..9 speed level
//    Y horn   X/x headlights      M manual      A auto
//    W follow-me   P patrol   N line follower   Z/z radar on/off
//  Words / voice (case-insensitive): forward, back, left, right, stop,
//    speed 5, horn, lights on, auto, manual, follow, patrol, line, radar on...
//  Structured:
//    D:<left>,<right>   joystick tank drive, -255..255 (manual mode)
//    TURN:<deg>         precise turn, + = left
//    SET:<key>=<value>, GET, DEFAULTS     settings (see settings.ino)
//    LINE:<mask>        line sensors from the ESP8266 (bit2 L, bit1 C, bit0 R)
//    LOWBAT             low battery warning from the ESP8266
// ===========================================================================

char wordToCommand(const String &w) {
  if (w == "FORWARD" || w == "GO" || w == "GO FORWARD")               return 'F';
  if (w == "BACK" || w == "BACKWARD" || w == "REVERSE")               return 'B';
  if (w == "LEFT" || w == "TURN LEFT")                                return 'L';
  if (w == "RIGHT" || w == "TURN RIGHT")                              return 'R';
  if (w == "FORWARD LEFT")                                            return 'G';
  if (w == "FORWARD RIGHT")                                           return 'H';
  if (w == "BACK LEFT" || w == "BACKWARD LEFT")                       return 'I';
  if (w == "BACK RIGHT" || w == "BACKWARD RIGHT")                     return 'J';
  if (w == "STOP")                                                    return 'S';
  if (w == "HORN" || w == "BUZZER" || w == "HONK")                    return 'Y';
  if (w == "HEADLIGHTS ON" || w == "LIGHTS ON" || w == "LIGHT ON")    return 'X';
  if (w == "HEADLIGHTS OFF" || w == "LIGHTS OFF" || w == "LIGHT OFF") return 'x';
  if (w == "AUTO" || w == "AUTOMATIC")                                return 'A';
  if (w == "MANUAL")                                                  return 'M';
  if (w == "FOLLOW LINE" || w == "LINE" || w == "LINE FOLLOW")        return 'N';
  if (w == "FOLLOW" || w == "FOLLOW ME")                              return 'W';
  if (w == "PATROL")                                                  return 'P';
  if (w == "RADAR ON" || w == "RADAR_ON" || w == "RADAR")             return 'Z';
  if (w == "RADAR OFF" || w == "RADAR_OFF")                           return 'z';
  if (w.startsWith("SPEED ")) {
    int lvl = w.substring(6).toInt();
    if (lvl >= 0 && lvl <= 9) return '0' + lvl;
  }
  return 0;
}

void executeCommand(char c) {
  // Commands accepted in every mode
  switch (c) {
    case 'S': stopNow(); if (mode != MODE_MANUAL) enterMode(MODE_MANUAL); return;
    case 'M': enterMode(MODE_MANUAL); return;
    case 'A': enterMode(MODE_AUTO);   return;
    case 'W': enterMode(MODE_FOLLOW); return;
    case 'P': enterMode(MODE_PATROL); return;
    case 'N': enterMode(MODE_LINE);   return;
    case 'Z': enterMode(MODE_RADAR);  return;
    case 'z': enterMode(MODE_MANUAL); return;
    case 'Y': horn();                 return;
    case 'X': setHeadlights(true);    return;
    case 'x': setHeadlights(false);   return;
  }
  if (c >= '0' && c <= '9') {
    cfg.speedLevel = c - '0';
    // Re-apply to a running manual move.
    if (mode == MODE_MANUAL && !joystickActive && (targetL || targetR)) {
      int p = levelPwm();
      setDrive(targetL > 0 ? p : (targetL < 0 ? -p : 0), targetR > 0 ? p : (targetR < 0 ? -p : 0));
    }
    return;
  }

  // Movement letters: manual mode only
  if (mode != MODE_MANUAL) return;
  joystickActive = false;

  bool forwardMove = (c == 'F' || c == 'G' || c == 'H');
  if (forwardMove && obstacleDetected) {
    beep(1, 60);
    reply(F("Obstacle ahead: only reverse/turn allowed"));
    return;
  }

  int p = levelPwm();
  switch (c) {
    case 'F': setDrive(p, p);           break;
    case 'B': setDrive(-p, -p);         break;
    case 'L': setDrive(-p, p);          break;
    case 'R': setDrive(p, -p);          break;
    case 'G': setDrive(p / 4, p);       break;
    case 'H': setDrive(p, p / 4);       break;
    case 'I': setDrive(-p / 4, -p);     break;
    case 'J': setDrive(-p, -p / 4);     break;
  }
}

// Joystick from the web dashboard: D:<left>,<right>
void joystickCommand(const String &args) {
  if (mode != MODE_MANUAL) return;
  int comma = args.indexOf(',');
  if (comma < 0) return;
  int l = args.substring(0, comma).toInt();
  int r = args.substring(comma + 1).toInt();
  if (obstacleDetected && l > 0 && r > 0) { l = 0; r = 0; }   // block forward only
  lastJoystickMs = millis();
  joystickActive = (l != 0 || r != 0);
  setDrive(l, r);
}

// Returns true if the text was a structured command.
bool structuredCommand(const String &text, const String &upper) {
  if (upper.startsWith("D:"))    { joystickCommand(text.substring(2)); return true; }
  if (upper.startsWith("LINE:")) {
    lineMask = text.substring(5).toInt() & 7;
    lastLineMs = millis();
    return true;
  }
  if (upper.startsWith("TURN:")) {
    if (mode == MODE_MANUAL) startTurn(text.substring(5).toInt());
    return true;
  }
  if (upper.startsWith("SET:")) {
    int eq = text.indexOf('=');
    if (eq < 0) return true;
    bool ok = applySetting(text.substring(4, eq), text.substring(eq + 1).toInt());
    if (!ok) reply(F("Unknown setting"));
    printSettings();
    return true;
  }
  if (upper == "PING")     { return true; }   // link test: the ACK is the answer
  if (upper == "GET")      { printSettings(); return true; }
  if (upper == "DEFAULTS") { defaultSettings(); saveSettings(); printSettings(); return true; }
  if (upper == "LOWBAT")   { beep(3, 80); reply(F("Battery low!")); return true; }
  return false;
}

void handleCommand(String text, bool fromBluetooth) {
  text.trim();
  if (text.length() == 0) return;

  // Keep the case of single characters (X vs x).
  if (text.length() == 1) { executeCommand(text.charAt(0)); return; }

  String upper = text;
  upper.toUpperCase();
  if (structuredCommand(text, upper)) return;

  char c = wordToCommand(upper);
  if (c) { executeCommand(c); return; }

  // A button held in the app can arrive as "FFFF" when no newline is sent.
  bool sameChar = true;
  for (unsigned i = 1; i < text.length(); i++) {
    if (text.charAt(i) != text.charAt(0)) { sameChar = false; break; }
  }
  if (sameChar) { executeCommand(text.charAt(0)); return; }

  // Ignore noise from the ESP8266 link (e.g. its boot messages).
  if (fromBluetooth) reply("Unknown command: " + text);
}

// ---------------------------------------------------------------------------
// ESP8266 link framing (SoftwareSerial is half-duplex, so bytes can be lost
// or corrupted while the Uno is transmitting telemetry):
//
//   <payload>*<XX>          XX = XOR of the payload bytes, 2 hex digits
//   payload = #<seq>:<cmd>  reliable: the Uno answers ACK:<seq>; the ESP
//                           resends until it gets the ACK (duplicates ignored)
//   payload = <cmd>         streamed (joystick D:, LINE:), no ACK
//
// Lines with a bad or missing checksum are dropped.
// ---------------------------------------------------------------------------
uint8_t xorChecksum(const String &s, unsigned len) {
  uint8_t x = 0;
  for (unsigned i = 0; i < len; i++) x ^= (uint8_t)s.charAt(i);
  return x;
}

void handleEspLine(const String &line) {
  int star = line.lastIndexOf('*');
  if (star < 1 || (unsigned)star + 3 != line.length()) { espFrameErrors++; return; }
  uint8_t expected = (uint8_t)strtol(line.substring(star + 1).c_str(), nullptr, 16);
  if (xorChecksum(line, star) != expected) { espFrameErrors++; return; }

  String payload = line.substring(0, star);
  if (payload.charAt(0) == '#') {
    int colon = payload.indexOf(':');
    if (colon < 2) { espFrameErrors++; return; }
    int seq = payload.substring(1, colon).toInt();
    espSerial.print(F("ACK:"));        // acknowledge first, even for duplicates
    espSerial.println(seq);
    if (seq == lastEspSeq) return;      // resend of a command already executed
    lastEspSeq = seq;
    payload = payload.substring(colon + 1);
  }
  handleCommand(payload, false);
}

void dispatchLine(const String &line, bool fromBluetooth) {
  if (fromBluetooth) handleCommand(line, true);
  else               handleEspLine(line);
}

// Collect characters into a line. A command ends with '\n' / '\r' or after a
// short silence, so apps that send single characters without newline work too.
void pollStream(Stream &port, String &buffer, unsigned long &lastCharMs, bool fromBluetooth) {
  while (port.available() > 0) {
    char ch = port.read();
    lastCharMs = millis();
    if (ch == '\n' || ch == '\r') {
      if (buffer.length()) { dispatchLine(buffer, fromBluetooth); buffer = ""; }
    } else if (buffer.length() < 40) {
      buffer += ch;
    }
  }
  if (buffer.length() && millis() - lastCharMs > CMD_IDLE_TIMEOUT_MS) {
    dispatchLine(buffer, fromBluetooth);
    buffer = "";
  }
}
