/*
  Bluetooth robot car - ESP8266 (NodeMCU) firmware (v3)
  -----------------------------------------------------
  - Wi-Fi access point (+ optional connection to your home Wi-Fi)
  - Dashboard at http://192.168.4.1 or http://vektor.local
      radar, live telemetry (WebSocket, 10 Hz), virtual joystick, D-pad,
      modes, precise turns, teach & replay, settings, obstacle log
  - OTA firmware updates over Wi-Fi (Arduino IDE: Tools > Port > robot)
  - Reads the optional IR line sensors and the battery voltage

  Serial link with the Uno (19200 baud):
    Uno -> ESP : RADAR:<angle>,<cm>
                 STATUS:<mode>,<speed>,<cm>,<lights>,<yaw>,<pwmL>,<pwmR>,<imu>,<obstacle>
                 SETTINGS:key=value,...
    ESP -> Uno : commands (F, S, 5, X, D:<l>,<r>, TURN:<deg>, SET:..., LINE:<mask>, LOWBAT)

  Libraries: ESP8266 core (ESP8266WiFi, ESP8266WebServer, ESP8266mDNS,
             ArduinoOTA, LittleFS) + "WebSockets" by Markus Sattler.
  Wiring   : NodeMCU TX -> Uno D2, Uno D13 -> 1k/2k divider -> NodeMCU RX.
             Unplug the NodeMCU RX wire while uploading over USB.
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include <WebSocketsServer.h>
#include <DNSServer.h>
#include "config.h"
#include "web_page.h"

ESP8266WebServer server(80);
WebSocketsServer ws(81);
DNSServer        dns;

// ---------------------------------------------------------------------------
// Persistent configuration (/config.txt, key=value lines)
// ---------------------------------------------------------------------------
struct Config {
  String apSsid   = DEFAULT_AP_SSID;
  String apPass   = DEFAULT_AP_PASS;
  String staSsid  = "";
  String staPass  = "";
  String hostname = DEFAULT_HOSTNAME;
  bool   lineInvert = false;   // set if your IR modules output HIGH on white
} conf;

void loadConfig() {
  File f = LittleFS.open("/config.txt", "r");
  if (!f) return;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    int eq = line.indexOf('=');
    if (eq < 0) continue;
    String k = line.substring(0, eq), v = line.substring(eq + 1);
    if      (k == "ap_ssid"  && v.length())      conf.apSsid = v;
    else if (k == "ap_pass"  && v.length() >= 8) conf.apPass = v;
    else if (k == "sta_ssid")                    conf.staSsid = v;
    else if (k == "sta_pass")                    conf.staPass = v;
    else if (k == "hostname" && v.length())      conf.hostname = v;
    else if (k == "line_invert")                 conf.lineInvert = (v == "1");
  }
  f.close();
}

void saveConfig() {
  File f = LittleFS.open("/config.txt", "w");
  if (!f) return;
  f.printf("ap_ssid=%s\nap_pass=%s\nsta_ssid=%s\nsta_pass=%s\nhostname=%s\nline_invert=%d\n",
           conf.apSsid.c_str(), conf.apPass.c_str(), conf.staSsid.c_str(), conf.staPass.c_str(),
           conf.hostname.c_str(), conf.lineInvert ? 1 : 0);
  f.close();
}

// ---------------------------------------------------------------------------
// Robot state (from the Uno)
// ---------------------------------------------------------------------------
char robotMode = '?';
int  robotSpeed = 0, robotDistance = 0, robotLights = 0, robotYaw = 0;
int  robotPwmL = 0, robotPwmR = 0, robotImu = 0, robotObstacle = 0;
unsigned long lastStatusMs = 0;
String robotSettings;                 // last "key=value,..." from the Uno

const int SWEEP_SLOTS = 91;           // 0..180 deg, one slot per 2 deg
int  sweep[SWEEP_SLOTS];
int  radarAngle = 90, radarDistance = 0;
unsigned long lastRadarMs = 0;
String pendingRadar;                  // "[a,d],[a,d]" not yet broadcast

// Sensors on the NodeMCU
int  lineMask = 0, lineCandidate = -1;
unsigned long lastLineSampleMs = 0, lastLineSentMs = 0;
int  batteryMv = 0;
unsigned long lastBatteryMs = 0, lastLowBatMs = 0;

// D-pad dead-man
bool padDriving = false;
unsigned long lastPadMs = 0;

// ---------------------------------------------------------------------------
// Teach mode
// ---------------------------------------------------------------------------
enum TeachState { TEACH_IDLE, TEACH_REC, TEACH_PLAY };
struct TeachStep { uint32_t t; char cmd[TEACH_CMD_LEN]; };
TeachStep  teach[TEACH_MAX_STEPS];
int        teachCount = 0, teachIndex = 0;
TeachState teachState = TEACH_IDLE;
unsigned long teachStartMs = 0;

// ---------------------------------------------------------------------------
// Link layer to the Uno.
// The Uno receives on SoftwareSerial, which is half-duplex: bytes that arrive
// while it is sending telemetry are lost or corrupted. So every line carries
// a checksum, and important commands are acknowledged and resent:
//   <payload>*<XX>            XX = XOR of the payload bytes (hex)
//   #<seq>:<cmd>*<XX>         reliable -> Uno replies ACK:<seq>
//   D:<l>,<r>*<XX>            joystick stream (a new one follows 100 ms later)
// ---------------------------------------------------------------------------
const int RQ_SIZE = 16;
String        rq[RQ_SIZE];               // reliable commands waiting to be sent
int           rqHead = 0, rqCount = 0;
int           inflightSeq = -1;          // -1 = nothing waiting for an ACK
String        inflightCmd;
uint8_t       inflightTries = 0;
unsigned long inflightSentMs = 0, inflightWaitMs = LINK_RETRY_MS;
int           nextSeq = 1;
unsigned long linkAcked = 0, linkLost = 0, linkRttMs = 0, lastPingSentMs = 0;
int           unoFrameErrors = 0;

void writeFramed(const String &payload) {
  uint8_t x = 0;
  for (unsigned i = 0; i < payload.length(); i++) x ^= (uint8_t)payload.charAt(i);
  char tail[5];
  snprintf(tail, sizeof(tail), "*%02X", x);
  Serial.print(payload);
  Serial.print(tail);
  Serial.print('\n');
}

bool isStreamed(const String &cmd) {
  return (cmd.startsWith("D:") && cmd != "D:0,0") || cmd.startsWith("LINE:");
}

void sendToRobot(const String &cmd) {
  if (isStreamed(cmd)) { writeFramed(cmd); return; }
  if (rqCount >= RQ_SIZE) { linkLost++; return; }   // queue full: drop
  rq[(rqHead + rqCount) % RQ_SIZE] = cmd;
  rqCount++;
}

void linkTxLoop() {
  unsigned long now = millis();
  if (inflightSeq < 0) {
    if (rqCount == 0) return;
    inflightCmd = rq[rqHead];
    rqHead = (rqHead + 1) % RQ_SIZE;
    rqCount--;
    inflightSeq = nextSeq;
    nextSeq = nextSeq >= 99 ? 1 : nextSeq + 1;
    inflightTries = 0;
  } else if (now - inflightSentMs < inflightWaitMs) {
    return;
  }
  if (inflightTries >= LINK_MAX_TRIES) {   // the Uno never answered
    linkLost++;
    inflightSeq = -1;
    return;
  }
  writeFramed("#" + String(inflightSeq) + ":" + inflightCmd);
  inflightTries++;
  inflightSentMs = now;
  inflightWaitMs = LINK_RETRY_MS + ESP.random() % (LINK_RETRY_JITTER_MS + 1);
}

void onAck(int seq) {
  if (seq != inflightSeq) return;          // late ACK of an older resend
  linkAcked++;
  linkRttMs = millis() - inflightSentMs;
  inflightSeq = -1;
  linkTxLoop();                            // send the next one right away
}

void resetLinkStats() { linkAcked = linkLost = 0; }

void teachRecord(const String &cmd) {
  if (teachState != TEACH_REC || teachCount >= TEACH_MAX_STEPS) return;
  teach[teachCount].t = millis() - teachStartMs;
  strncpy(teach[teachCount].cmd, cmd.c_str(), TEACH_CMD_LEN - 1);
  teach[teachCount].cmd[TEACH_CMD_LEN - 1] = 0;
  teachCount++;
}

void teachCommand(const String &what) {
  if (what == "REC") {
    teachCount = 0;
    teachState = TEACH_REC;
    teachStartMs = millis();
  } else if (what == "STOP") {
    if (teachState == TEACH_REC) teachRecord("S");
    if (teachState == TEACH_PLAY) sendToRobot("S");
    teachState = TEACH_IDLE;
  } else if (what == "PLAY" && teachCount > 0) {
    sendToRobot("M");
    teachState = TEACH_PLAY;
    teachIndex = 0;
    teachStartMs = millis() + 300;  // let the mode switch settle
  }
}

void teachLoop() {
  if (teachState != TEACH_PLAY) return;
  long now = (long)(millis() - teachStartMs);
  while (teachIndex < teachCount && now >= (long)teach[teachIndex].t) {
    sendToRobot(teach[teachIndex].cmd);
    teachIndex++;
  }
  if (teachIndex >= teachCount) teachState = TEACH_IDLE;
}

// ---------------------------------------------------------------------------
// Commands from the dashboard (WebSocket or /cmd)
// ---------------------------------------------------------------------------
bool isSignedInt(const String &s) {
  if (!s.length()) return false;
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s.charAt(i);
    if (!(isdigit(c) || (i == 0 && c == '-'))) return false;
  }
  return true;
}

// Only well-formed commands are relayed to the Uno.
bool isAllowedCommand(const String &c) {
  if (c.length() == 1) return strchr("FBLRGHIJSYXxAMWPNZz0123456789", c.charAt(0)) != nullptr;
  if (c == "RADAR_ON" || c == "RADAR_OFF" || c == "GET" || c == "DEFAULTS") return true;
  if (c.startsWith("D:")) {
    int comma = c.indexOf(',');
    return comma > 2 && isSignedInt(c.substring(2, comma)) && isSignedInt(c.substring(comma + 1));
  }
  if (c.startsWith("TURN:")) return isSignedInt(c.substring(5));
  if (c.startsWith("SET:")) {
    int eq = c.indexOf('=');
    return eq > 4 && c.length() < 30 && isSignedInt(c.substring(eq + 1));
  }
  return false;
}

bool isDriveCommand(const String &c) {
  return c.startsWith("D:") || (c.length() == 1 && strchr("FBLRGHIJS0123456789", c.charAt(0)));
}

// Returns false if the command was rejected.
bool handleDashboardCommand(String c) {
  c.trim();
  if (c.startsWith("TEACH:")) { teachCommand(c.substring(6)); return true; }
  if (c == "LINKTEST") {                   // 15 acknowledged pings
    resetLinkStats();
    for (int i = 0; i < 15; i++) sendToRobot("PING");
    return true;
  }
  if (!isAllowedCommand(c)) return false;

  if (teachState == TEACH_PLAY) teachState = TEACH_IDLE;   // user takes over
  sendToRobot(c);
  if (isDriveCommand(c)) teachRecord(c);

  if (c.length() == 1 && strchr("FBLRGHIJ", c.charAt(0))) {
    padDriving = true;
    lastPadMs = millis();
  } else if (c == "S") {
    padDriving = false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// Telemetry
// ---------------------------------------------------------------------------
const char *teachName() {
  return teachState == TEACH_REC ? "rec" : (teachState == TEACH_PLAY ? "play" : "idle");
}

String telemetryJson(bool fullSweep) {
  unsigned long now = millis();
  bool link  = lastStatusMs && now - lastStatusMs < LINK_TIMEOUT_MS;
  bool radar = lastRadarMs && now - lastRadarMs < RADAR_TIMEOUT_MS;
  String j;
  j.reserve(fullSweep ? 900 : 400);
  j += F("{\"link\":");   j += link ? 1 : 0;
  j += F(",\"mode\":\""); j += link ? robotMode : '?'; j += '"';
  j += F(",\"spd\":");    j += robotSpeed;
  j += F(",\"d\":");      j += robotDistance;
  j += F(",\"li\":");     j += robotLights;
  j += F(",\"yaw\":");    j += robotYaw;
  j += F(",\"pl\":");     j += robotPwmL;
  j += F(",\"pr\":");     j += robotPwmR;
  j += F(",\"imu\":");    j += robotImu;
  j += F(",\"obs\":");    j += robotObstacle;
  j += F(",\"bat\":");    j += batteryMv;
  j += F(",\"line\":");   j += lineMask;
  j += F(",\"radar\":");  j += radar ? 1 : 0;
  j += F(",\"ra\":");     j += radarAngle;
  j += F(",\"rd\":");     j += radarDistance;
  j += F(",\"teach\":\""); j += teachName(); j += '"';
  j += F(",\"steps\":");  j += teachCount;
  j += F(",\"sta\":\"");  if (WiFi.status() == WL_CONNECTED) j += WiFi.localIP().toString(); j += '"';
  j += F(",\"rtt\":");    j += linkRttMs;
  j += F(",\"ack\":");    j += linkAcked;
  j += F(",\"lost\":");   j += linkLost;
  j += F(",\"ferr\":");   j += unoFrameErrors;
  j += F(",\"pts\":[");   j += pendingRadar; j += ']';
  if (fullSweep) {
    j += F(",\"sweep\":[");
    for (int i = 0; i < SWEEP_SLOTS; i++) { if (i) j += ','; j += sweep[i]; }
    j += ']';
  }
  j += '}';
  return j;
}

unsigned long lastBroadcastMs = 0;
void broadcastTelemetry() {
  if (millis() - lastBroadcastMs < BROADCAST_MS) return;
  lastBroadcastMs = millis();
  if (ws.connectedClients() > 0) {
    String j = telemetryJson(false);
    ws.broadcastTXT(j);
  }
  pendingRadar = "";
}

String jsonEscape(const String &s) {
  String o;
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s.charAt(i);
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c >= 0x20) o += c;
  }
  return o;
}

void broadcastSettings() {
  String j = F("{\"settings\":\"");
  j += jsonEscape(robotSettings);
  j += F("\"}");
  ws.broadcastTXT(j);
}

// ---------------------------------------------------------------------------
// Serial link with the Uno
// ---------------------------------------------------------------------------
void parseStatus(const String &line) {
  // STATUS:M,9,200,0,-12,150,150,1,0,0
  int v[9] = {0};
  robotMode = line.charAt(7);
  int start = line.indexOf(',') + 1;
  if (start <= 0) return;
  for (int i = 0; i < 9; i++) {
    int next = line.indexOf(',', start);
    v[i] = line.substring(start, next < 0 ? line.length() : next).toInt();
    if (next < 0) break;
    start = next + 1;
  }
  robotSpeed = v[0]; robotDistance = v[1]; robotLights = v[2]; robotYaw = v[3];
  robotPwmL = v[4];  robotPwmR = v[5];     robotImu = v[6];    robotObstacle = v[7];
  unoFrameErrors = v[8];
  lastStatusMs = millis();
}

void parseLine(const String &line) {
  if (line.startsWith("ACK:")) {
    onAck(line.substring(4).toInt());
  } else if (line.startsWith("RADAR:")) {
    int sep = line.indexOf(',');
    if (sep < 0) return;
    int a = line.substring(6, sep).toInt();
    int d = line.substring(sep + 1).toInt();
    if (a < 0 || a > 180) return;
    radarAngle = a; radarDistance = d;
    sweep[a / 2] = d;
    lastRadarMs = millis();
    if (pendingRadar.length() < 300) {
      if (pendingRadar.length()) pendingRadar += ',';
      pendingRadar += '['; pendingRadar += a; pendingRadar += ','; pendingRadar += d; pendingRadar += ']';
    }
  } else if (line.startsWith("STATUS:")) {
    parseStatus(line);
  } else if (line.startsWith("SETTINGS:")) {
    robotSettings = line.substring(9);
    broadcastSettings();
  }
}

String linkBuffer;
void readLink() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n') {
      linkBuffer.trim();
      if (linkBuffer.length()) parseLine(linkBuffer);
      linkBuffer = "";
    } else if (linkBuffer.length() < 120) {
      linkBuffer += ch;
    } else {
      linkBuffer = "";   // garbage, resync on next newline
    }
  }
}

// ---------------------------------------------------------------------------
// Sensors
// ---------------------------------------------------------------------------
int readLineMask() {
  // TCRT5000 modules: DO is LOW over a white floor and HIGH over a black line.
  int m = (digitalRead(PIN_IR_LEFT) << 2) | (digitalRead(PIN_IR_CENTER) << 1) | digitalRead(PIN_IR_RIGHT);
  return conf.lineInvert ? (~m & 7) : m;
}

void sensorsLoop() {
  unsigned long now = millis();

  if (now - lastLineSampleMs >= LINE_SAMPLE_MS) {
    lastLineSampleMs = now;
    int m = readLineMask();
    bool stable = (m == lineCandidate);      // debounce: 2 equal samples
    lineCandidate = m;
    if ((stable && m != lineMask) || now - lastLineSentMs >= LINE_HEARTBEAT_MS) {
      if (stable) lineMask = m;
      sendToRobot("LINE:" + String(lineMask));
      lastLineSentMs = now;
    }
  }

  if (now - lastBatteryMs >= BATTERY_SAMPLE_MS) {
    lastBatteryMs = now;
    long sum = 0;
    for (int i = 0; i < 8; i++) sum += analogRead(A0);
    int raw = sum / 8;
    batteryMv = raw < BATTERY_MIN_RAW ? 0 : (int)(raw * BATTERY_FULL_SCALE_MV / 1023.0);
    if (batteryMv > 0 && batteryMv < LOW_BATTERY_MV &&
        (lastLowBatMs == 0 || now - lastLowBatMs > LOWBAT_REPEAT_MS)) {
      lastLowBatMs = now;
      sendToRobot("LOWBAT");
    }
  }
}

// ---------------------------------------------------------------------------
// HTTP + WebSocket handlers
// ---------------------------------------------------------------------------
void handleRoot() { server.send_P(200, "text/html", DASHBOARD_HTML); }

void handleData() { server.send(200, "application/json", telemetryJson(true)); }

void handleCmd() {
  bool ok = handleDashboardCommand(server.arg("c"));
  server.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "rejected");
}

// GET /config -> current settings (passwords are never sent back)
void handleConfigGet() {
  String j = F("{\"ap_ssid\":\"");
  j += jsonEscape(conf.apSsid);
  j += F("\",\"sta_ssid\":\""); j += jsonEscape(conf.staSsid);
  j += F("\",\"hostname\":\""); j += jsonEscape(conf.hostname);
  j += F("\",\"line_invert\":"); j += conf.lineInvert ? 1 : 0;
  j += F(",\"robot\":\"");       j += jsonEscape(robotSettings);
  j += F("\"}");
  server.send(200, "application/json", j);
}

// POST /config -> save Wi-Fi settings and reboot
void handleConfigPost() {
  if (server.hasArg("ap_ssid") && server.arg("ap_ssid").length()) conf.apSsid = server.arg("ap_ssid");
  if (server.arg("ap_pass").length() >= 8) conf.apPass = server.arg("ap_pass");
  if (server.hasArg("sta_ssid")) conf.staSsid = server.arg("sta_ssid");
  if (server.arg("sta_pass").length()) conf.staPass = server.arg("sta_pass");
  if (server.hasArg("hostname") && server.arg("hostname").length()) conf.hostname = server.arg("hostname");
  conf.lineInvert = server.arg("line_invert") == "1";
  saveConfig();
  server.send(200, "text/plain", "Saved. Rebooting...");
  delay(500);
  ESP.restart();
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length) {
  if (type == WStype_CONNECTED) {
    String j = telemetryJson(true);   // full radar map for the new client
    ws.sendTXT(num, j);
    if (robotSettings.length()) broadcastSettings();
    else sendToRobot("GET");
  } else if (type == WStype_TEXT) {
    String msg = (const char *)payload;
    handleDashboardCommand(msg);
  }
}

// ---------------------------------------------------------------------------
// Setup / loop
// ---------------------------------------------------------------------------
void setupWifi() {
  if (conf.staSsid.length()) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(conf.staSsid.c_str(), conf.staPass.c_str());   // connects in the background
  } else {
    WiFi.mode(WIFI_AP);
  }
  WiFi.softAP(conf.apSsid.c_str(), conf.apPass.c_str());
  WiFi.hostname(conf.hostname);
}

void setupOta() {
  ArduinoOTA.setHostname(conf.hostname.c_str());
  ArduinoOTA.setPassword(conf.apPass.c_str());
  // Stop the car before flashing (sent directly: the queue is not serviced during OTA).
  ArduinoOTA.onStart([]() { writeFramed("S"); delay(20); writeFramed("S"); });
  ArduinoOTA.begin();                                // also starts mDNS (vektor.local)
  MDNS.addService("http", "tcp", 80);
}

void setup() {
  Serial.begin(LINK_BAUD);
  linkBuffer.reserve(120);
  pinMode(PIN_IR_LEFT, INPUT);
  pinMode(PIN_IR_CENTER, INPUT);
  pinMode(PIN_IR_RIGHT, INPUT);
  for (int i = 0; i < SWEEP_SLOTS; i++) sweep[i] = 0;

  // Random first sequence number: after an ESP reboot the Uno must not mistake
  // the first new command for a resend of the last old one.
  nextSeq = 1 + (ESP.random() % 99);

  LittleFS.begin();
  loadConfig();
  setupWifi();
  setupOta();

  // Captive portal: every name resolves to the robot, so phones pop up the
  // dashboard ("Sign in to network") and any address typed in the browser works.
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/cmd", handleCmd);
  server.on("/config", HTTP_GET, handleConfigGet);
  server.on("/config", HTTP_POST, handleConfigPost);
  server.onNotFound([]() {                 // captive-portal checks land here
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();

  ws.begin();
  ws.onEvent(onWsEvent);
  // Nothing is printed on Serial: that port is the link to the Uno.
}

void loop() {
  ArduinoOTA.handle();
  MDNS.update();
  dns.processNextRequest();
  server.handleClient();
  ws.loop();
  readLink();
  linkTxLoop();

  // Keep-alive ping so the dashboard always shows a fresh round-trip time.
  if (millis() - lastPingSentMs > LINK_PING_MS && rqCount == 0 && inflightSeq < 0) {
    lastPingSentMs = millis();
    sendToRobot("PING");
  }
  sensorsLoop();
  teachLoop();

  // D-pad dead-man: if the page stops repeating a drive letter, stop the robot.
  if (padDriving && millis() - lastPadMs > PAD_DEADMAN_MS) {
    sendToRobot("S");
    padDriving = false;
  }

  broadcastTelemetry();
}
