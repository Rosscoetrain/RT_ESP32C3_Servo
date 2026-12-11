#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ESPAsyncWebServer.h>
#include <Preferences.h>

#include "defines.h"
#include "Servo.h"

struct ServoSettings {
  uint8_t servo1Closed;
  uint8_t servo1Thrown;
  uint32_t servo1TravelMs;
  uint8_t servo2Closed;
  uint8_t servo2Thrown;
  uint32_t servo2TravelMs;
};

ServoSettings settings;
Servo servo1(SERVO_1_PIN);
Servo servo2(SERVO_2_PIN);
AsyncWebServer webServer(80);
String serialInput;
String activeSsid;
String activePassword;
bool isFallbackApMode = false;
bool restartRequested = false;
unsigned long restartAt = 0;

constexpr unsigned long WIFI_RECONNECT_INTERVAL_MS = 30000;

uint8_t constrainedAngle(int value) {
  if (value < 0) return 0;
  if (value > 180) return 180;
  return static_cast<uint8_t>(value);
}

uint32_t constrainedTravel(long value) {
  if (value < 0) return 0;
  if (value > 30000) return 30000;
  return static_cast<uint32_t>(value);
}

void loadSettings() {
  Preferences preferences;
  preferences.begin(NVS_NAMESPACE, true);

  settings.servo1Closed = constrainedAngle(
    preferences.getUChar(NVS_SERVO1_CLOSED_ANGLE, SERVO_CLOSED_ANGLE));
  settings.servo1Thrown = constrainedAngle(
    preferences.getUChar(NVS_SERVO1_THROWN_ANGLE, SERVO_THROWN_ANGLE));
  settings.servo1TravelMs = constrainedTravel(
    preferences.getUInt(NVS_SERVO1_TRAVEL_TIME_MS, SERVO_1_TRAVEL_TIME_MS));
  settings.servo2Closed = constrainedAngle(
    preferences.getUChar(NVS_SERVO2_CLOSED_ANGLE, SERVO_CLOSED_ANGLE));
  settings.servo2Thrown = constrainedAngle(
    preferences.getUChar(NVS_SERVO2_THROWN_ANGLE, SERVO_THROWN_ANGLE));
  settings.servo2TravelMs = constrainedTravel(
    preferences.getUInt(NVS_SERVO2_TRAVEL_TIME_MS, SERVO_2_TRAVEL_TIME_MS));
  activeSsid = preferences.getString(NVS_WIFI_SSID, WIFI_SSID);
  activePassword = preferences.getString(NVS_WIFI_PASSWORD, WIFI_PASSWORD);

  preferences.end();
}

void saveSettings() {
  Preferences preferences;
  preferences.begin(NVS_NAMESPACE, false);
  preferences.putUChar(NVS_SERVO1_CLOSED_ANGLE, settings.servo1Closed);
  preferences.putUChar(NVS_SERVO1_THROWN_ANGLE, settings.servo1Thrown);
  preferences.putUInt(NVS_SERVO1_TRAVEL_TIME_MS, settings.servo1TravelMs);
  preferences.putUChar(NVS_SERVO2_CLOSED_ANGLE, settings.servo2Closed);
  preferences.putUChar(NVS_SERVO2_THROWN_ANGLE, settings.servo2Thrown);
  preferences.putUInt(NVS_SERVO2_TRAVEL_TIME_MS, settings.servo2TravelMs);
  preferences.end();
}

void saveWifiSettings(const String &ssid, const String &password) {
  Preferences preferences;
  preferences.begin(NVS_NAMESPACE, false);
  preferences.putString(NVS_WIFI_SSID, ssid);
  preferences.putString(NVS_WIFI_PASSWORD, password);
  preferences.end();
}

void scheduleRestart(uint32_t delayMs = 250) {
  restartRequested = true;
  restartAt = millis() + delayMs;
}

void applySettings() {
  servo1.setTravelTime(settings.servo1TravelMs);
  servo2.setTravelTime(settings.servo2TravelMs);
  servo1.moveTo(settings.servo1Closed);
  servo2.moveTo(settings.servo2Closed);
}

const char controlPage[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>ESP32C3 Servo Controller</title>
  <style>
    body{font-family:sans-serif;margin:24px;background:#f4f4f4;color:#222}
    main{max-width:680px;margin:auto}
    section{background:white;border-radius:8px;padding:16px;margin:16px 0;box-shadow:0 1px 4px #ccc}
    .row{display:flex;gap:8px;flex-wrap:wrap;margin:8px 0}
    button,input{font-size:16px;padding:8px}
    label{display:block;margin-top:8px}
  </style>
</head>
<body>
<main>
  <h1>ESP32C3 Servo Controller</h1>
  <section>
    <h2>Servo 1</h2>
    <div class="row">
      <button onclick="moveServo(1,'closed')">Close</button>
      <button onclick="moveServo(1,'thrown')">Throw</button>
    </div>
  </section>
  <section>
    <h2>Servo 2</h2>
    <div class="row">
      <button onclick="moveServo(2,'closed')">Close</button>
      <button onclick="moveServo(2,'thrown')">Throw</button>
    </div>
  </section>
  <section>
    <h2>Configuration</h2>
    <div class="row">
      <div><label>Servo 1 closed</label><input id="s1c" type="number" min="0" max="180"></div>
      <div><label>Servo 1 thrown</label><input id="s1t" type="number" min="0" max="180"></div>
      <div><label>Servo 1 travel ms</label><input id="s1m" type="number" min="0" max="30000"></div>
    </div>
    <div class="row">
      <div><label>Servo 2 closed</label><input id="s2c" type="number" min="0" max="180"></div>
      <div><label>Servo 2 thrown</label><input id="s2t" type="number" min="0" max="180"></div>
      <div><label>Servo 2 travel ms</label><input id="s2m" type="number" min="0" max="30000"></div>
    </div>
    <button onclick="saveSettings()">Save settings</button>
  </section>
  <section>
    <h2>Wi-Fi</h2>
    <div class="row">
      <div><label>SSID</label><input id="wifiSsid" type="text"></div>
      <div><label>Password</label><input id="wifiPassword" type="password"></div>
    </div>
    <button onclick="saveWifi()">Save Wi-Fi and restart</button>
    <button type="button" onclick="clearWifi()">Clear Wi-Fi and use AP mode</button>
  </section>
  <p id="message"></p>
</main>
<script>
async function moveServo(servo,state){await fetch('/api/move?servo='+servo+'&state='+state)}
async function saveSettings(){
  const p=new URLSearchParams({
    s1c:s1c.value,s1t:s1t.value,s1m:s1m.value,
    s2c:s2c.value,s2t:s2t.value,s2m:s2m.value
  });
  const r=await fetch('/api/settings?'+p);
  document.getElementById('message').textContent=r.ok?'Settings saved':'Invalid settings';
}
async function saveWifi(){
  const p=new URLSearchParams({ssid:wifiSsid.value, password:wifiPassword.value});
  const r=await fetch('/api/wifi?'+p);
  const d=await r.json();
  document.getElementById('message').textContent=r.ok?'Wi-Fi saved; restarting...':d.error||'Wi-Fi settings failed';
}
async function clearWifi(){
  if(!confirm('Clear Wi-Fi credentials and start access-point-only mode?')) return;
  try{
    const r=await fetch('/api/wifi?clear=1&ssid=&password=',{cache:'no-store'});
    const d=await r.json();
    document.getElementById('message').textContent=r.ok?'Wi-Fi cleared; restarting...':d.error||'Wi-Fi clear failed';
  }catch(error){
    document.getElementById('message').textContent='Wi-Fi clear request failed';
  }
}
async function load(){
  const r=await fetch('/api/status');
  const d=await r.json();
  s1c.value=d.servo1Closed;s1t.value=d.servo1Thrown;s1m.value=d.servo1TravelMs;
  s2c.value=d.servo2Closed;s2t.value=d.servo2Thrown;s2m.value=d.servo2TravelMs;
  wifiSsid.value=d.wifiSsid;wifiPassword.value=d.wifiPassword;
}
load();
</script>
</body>
</html>
)HTML";

bool readAngle(AsyncWebServerRequest *request, const char *name, uint8_t &value) {
  if (!request->hasParam(name)) return false;
  String text = request->getParam(name)->value();
  if (text.length() == 0) return false;
  int parsed = text.toInt();
  if (parsed < 0 || parsed > 180) return false;
  value = static_cast<uint8_t>(parsed);
  return true;
}

bool readTravel(AsyncWebServerRequest *request, const char *name, uint32_t &value) {
  if (!request->hasParam(name)) return false;
  String text = request->getParam(name)->value();
  if (text.length() == 0) return false;
  long parsed = text.toInt();
  if (parsed < 0 || parsed > 30000) return false;
  value = static_cast<uint32_t>(parsed);
  return true;
}

String jsonEscape(const String &value) {
  String escaped;
  escaped.reserve(value.length() + 8);
  for (char character : value) {
    if (character == '"' || character == '\\') escaped += '\\';
    escaped += character;
  }
  return escaped;
}

void setupWebServer() {
  webServer.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", controlPage);
  });

  webServer.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *request) {
    String response = "{";
    response += "\"servo1Closed\":" + String(settings.servo1Closed) + ",";
    response += "\"servo1Thrown\":" + String(settings.servo1Thrown) + ",";
    response += "\"servo1TravelMs\":" + String(settings.servo1TravelMs) + ",";
    response += "\"servo2Closed\":" + String(settings.servo2Closed) + ",";
    response += "\"servo2Thrown\":" + String(settings.servo2Thrown) + ",";
    response += "\"servo2TravelMs\":" + String(settings.servo2TravelMs) + ",";
    response += "\"wifiSsid\":\"" + jsonEscape(activeSsid) + "\",";
    response += "\"wifiPassword\":\"" + jsonEscape(activePassword) + "\",";
    response += "\"networkMode\":\"" + String(isFallbackApMode ? "access-point" : "station") + "\",";
    response += "\"networkAddress\":\"" + jsonEscape(
      isFallbackApMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString()) + "\"";
    response += "}";
    request->send(200, "application/json", response);
  });

  webServer.on("/api/wifi", HTTP_GET, [](AsyncWebServerRequest *request) {
    const bool clearRequested =
      request->hasParam("clear") &&
      request->getParam("clear")->value() == "1";
    String ssid = request->hasParam("ssid")
      ? request->getParam("ssid")->value()
      : "";
    ssid.trim();
    if (ssid.length() > 32) {
      request->send(400, "application/json", "{\"error\":\"SSID must be at most 32 characters\"}");
      return;
    }

    String password = request->hasParam("password")
      ? request->getParam("password")->value()
      : "";
    if (password.length() > 64) {
      request->send(400, "application/json", "{\"error\":\"Password must be at most 64 characters\"}");
      return;
    }

    if (clearRequested || ssid.length() == 0) {
      saveWifiSettings("", "");
      activeSsid = "";
      activePassword = "";
      request->send(200, "application/json", "{\"ok\":true,\"cleared\":true}");
      scheduleRestart();
      return;
    }

    saveWifiSettings(ssid, password);
    activeSsid = ssid;
    activePassword = password;
    request->send(200, "application/json", "{\"ok\":true}");
    scheduleRestart();
  });

  webServer.on("/api/wifi/clear", HTTP_GET, [](AsyncWebServerRequest *request) {
    saveWifiSettings("", "");
    activeSsid = "";
    activePassword = "";
    request->send(200, "application/json", "{\"ok\":true}");
    scheduleRestart();
  });

  webServer.on("/api/move", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("servo") || !request->hasParam("state")) {
      request->send(400, "application/json", "{\"error\":\"servo and state are required\"}");
      return;
    }
    int servo = request->getParam("servo")->value().toInt();
    String state = request->getParam("state")->value();
    if (state != "closed" && state != "thrown") {
      request->send(400, "application/json", "{\"error\":\"state must be closed or thrown\"}");
      return;
    }
    if (servo == 1) {
      servo1.moveTo(state == "closed" ? settings.servo1Closed : settings.servo1Thrown);
      Serial.println("Moving servo 1");
    } else if (servo == 2) {
      servo2.moveTo(state == "closed" ? settings.servo2Closed : settings.servo2Thrown);
      Serial.println("Moving servo 2");
    } else {
      request->send(400, "application/json", "{\"error\":\"servo must be 1 or 2\"}");
      return;
    }
    request->send(200, "application/json", "{\"ok\":true}");
  });

  webServer.on("/api/settings", HTTP_GET, [](AsyncWebServerRequest *request) {
    ServoSettings next = settings;
    if (!readAngle(request, "s1c", next.servo1Closed) ||
        !readAngle(request, "s1t", next.servo1Thrown) ||
        !readTravel(request, "s1m", next.servo1TravelMs) ||
        !readAngle(request, "s2c", next.servo2Closed) ||
        !readAngle(request, "s2t", next.servo2Thrown) ||
        !readTravel(request, "s2m", next.servo2TravelMs)) {
      request->send(400, "application/json", "{\"error\":\"invalid servo settings\"}");
      return;
    }
    settings = next;
    saveSettings();
    applySettings();
    request->send(200, "application/json", "{\"ok\":true}");
  });

  webServer.onNotFound([](AsyncWebServerRequest *request) {
    request->send(404, "text/plain", "Not found");
  });
  webServer.begin();
}

void moveServoFromSerial(uint8_t servo, const String &position) {
  if (servo == 1) {
    servo1.moveTo(position == "C" ? settings.servo1Closed : settings.servo1Thrown);
  } else if (servo == 2) {
    servo2.moveTo(position == "C" ? settings.servo2Closed : settings.servo2Thrown);
  }
}

void processSerialCommand(String command) {
  command.trim();
  String upperCommand = command;
  upperCommand.toUpperCase();
  if (upperCommand.startsWith("WS ")) {
    String ssid = command.substring(3);
    ssid.trim();
    if (ssid.length() > 0 && ssid.length() <= 32) {
      saveWifiSettings(ssid, activePassword);
      Serial.println("SSID saved; restarting");
      scheduleRestart();
    } else {
      Serial.println("Invalid SSID");
    }
  } else if (upperCommand.startsWith("WP ")) {
    String password = command.substring(3);
    password.trim();
    if (password.length() <= 64) {
      saveWifiSettings(activeSsid, password);
      Serial.println("Password saved; restarting");
      scheduleRestart();
    } else {
      Serial.println("Invalid password");
    }
  } else if (upperCommand == "WCLEAR") {
    saveWifiSettings("", "");
    Serial.println("Wi-Fi credentials cleared; restarting in AP mode");
    scheduleRestart();
  } else if (upperCommand == "1C" || upperCommand == "1T" || upperCommand == "2C" || upperCommand == "2T") {
    moveServoFromSerial(upperCommand[0] - '0', upperCommand.substring(1));
    Serial.println("OK");
  } else if (upperCommand == "STATUS") {
    Serial.printf("Servo1 %u/%u deg, %lu ms; Servo2 %u/%u deg, %lu ms\n",
      settings.servo1Closed, settings.servo1Thrown, settings.servo1TravelMs,
      settings.servo2Closed, settings.servo2Thrown, settings.servo2TravelMs);
  } else if (upperCommand == "RESET") {
    Serial.println("Restarting");
    delay(100);
    ESP.restart();
  } else if (command.length() > 0) {
    Serial.println("Commands: 1C 1T 2C 2T STATUS WS WP WCLEAR RESET");
  }
}

void startAccessPointFallback() {
  isFallbackApMode = true;
  WiFi.mode(WIFI_OFF);
  delay(100);
  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_15dBm);

  const IPAddress apAddress(192, 168, 4, 1);
  const IPAddress apGateway(192, 168, 4, 1);
  const IPAddress apSubnet(255, 255, 255, 0);
  WiFi.softAPConfig(apAddress, apGateway, apSubnet);

  String fallbackSsid = "rt-esp32c3-servo_AP";
  if (!WiFi.softAP(fallbackSsid.c_str(), nullptr, 1, false, 4)) {
    Serial.println("Wi-Fi AP start failed - retrying");
    WiFi.mode(WIFI_OFF);
    delay(200);
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(apAddress, apGateway, apSubnet);
    WiFi.softAP(fallbackSsid.c_str(), nullptr, 6, false, 4);
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);

  loadSettings();
  servo1.setTravelTime(settings.servo1TravelMs);
  servo2.setTravelTime(settings.servo2TravelMs);
  servo1.begin(settings.servo1Closed);
  servo2.begin(settings.servo2Closed);

  WiFi.persistent(false);
  WiFi.setHostname("rt-esp32c3-servo");

  if (activeSsid.length() == 0) {
    Serial.println("No saved station Wi-Fi credentials - starting AP mode");
    startAccessPointFallback();
  } else {
    WiFi.mode(WIFI_STA);
    if (!WiFi.disconnect(true)) {
      Serial.println("Wi-Fi cleanup before connect failed");
    }
    delay(200);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);

    Serial.printf("Connecting to Wi-Fi SSID '%s' (password length %u)\n",
      activeSsid.c_str(), (unsigned int)activePassword.length());

    int networkCount = WiFi.scanNetworks();
    bool targetFound = false;
    for (int i = 0; i < networkCount; i++) {
      if (WiFi.SSID(i) == activeSsid) {
        targetFound = true;
        Serial.printf("Configured SSID found: RSSI %d dBm\n", WiFi.RSSI(i));
      }
    }
    if (!targetFound) {
      Serial.printf("Configured SSID not found (scan result %d)\n", networkCount);
    }
    WiFi.scanDelete();

    WiFi.begin(activeSsid.c_str(), activePassword.c_str());
    unsigned long connectionStartedAt = millis();
    while (WiFi.status() != WL_CONNECTED &&
           millis() - connectionStartedAt < 15000) {
      Serial.print(".");
      delay(250);
    }
    Serial.println();

    isFallbackApMode = WiFi.status() != WL_CONNECTED;
    if (isFallbackApMode) {
      Serial.println("Wi-Fi station connection failed - starting AP fallback");
      startAccessPointFallback();
    }
  }

  if (MDNS.begin("rt-esp32c3-servo")) {
    MDNS.addService("http", "tcp", 80);
  } else {
    Serial.println("mDNS start failed");
  }

  setupWebServer();

  Serial.println("RT ESP32C3 servo controller started");
  if (isFallbackApMode) {
    Serial.printf("AP: %s\nWeb server: http://%s\n",
      WiFi.softAPSSID().c_str(),
      WiFi.softAPIP().toString().c_str());
  } else {
    Serial.printf("Station: %s\nWeb server: http://%s\n",
      activeSsid.c_str(),
      WiFi.localIP().toString().c_str());
  }
  Serial.println("Commands: 1C 1T 2C 2T STATUS WS WP WCLEAR RESET");
}

void loop() {
  unsigned long now = millis();
  servo1.update(now);
  servo2.update(now);

  if (restartRequested && (long)(millis() - restartAt) >= 0) {
    ESP.restart();
  }

  if (!isFallbackApMode) {
    static unsigned long lastWifiReconnectAttempt = 0;
    bool isWifiConnected = WiFi.status() == WL_CONNECTED;

    if (!isWifiConnected &&
        millis() - lastWifiReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS) {
      lastWifiReconnectAttempt = millis();
      WiFi.mode(WIFI_STA);
      WiFi.begin(activeSsid.c_str(), activePassword.c_str());
    }
  }

  while (Serial.available()) {
    char character = static_cast<char>(Serial.read());
    if (character == '\n' || character == '\r') {
      if (serialInput.length() > 0) {
        processSerialCommand(serialInput);
        serialInput = "";
      }
    } else {
      serialInput += character;
    }
  }

  delay(5);
}