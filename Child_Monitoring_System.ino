#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Wire.h>
#include "DHTesp.h"

// WIFI 
const char* WIFI_SSID = "iPhone";
const char* WIFI_PASS = "01234567";

//  LOGIN
const char* DASH_USER = "namana";
const char* DASH_PASS = "naman16";

// Set this to true only if you really want fixed IP again
const bool USE_STATIC_IP = false;

IPAddress local_IP(192, 168, 2, 200);
IPAddress gateway(192, 168, 2, 1);
IPAddress subnet(255, 255, 255, 0);

const char* MDNS_NAME = "childmonitor";

// GPIO MAP 
const int PIN_FAN       = 21;
const int PIN_LIGHT     = 45;
const int PIN_BUZZ      = 14;
const int PIN_LED1      = 42;
const int PIN_LED2      = 47;
const int PIN_DHT       = 41;
const int I2C_SDA_PIN   = 40;   // BH1750 SDA
const int I2C_SCL_PIN   = 38;   // BH1750 SCL
const int SOUND_ADC_PIN = 1;

// SAFE RANGES 
const float TEMP_MIN = 18.0;
const float TEMP_MAX = 26.0;
const float HUM_MIN  = 30.0;
const float HUM_MAX  = 60.0;

// SETTINGS 
const int SOUND_THRESHOLD = 72;
const unsigned long SOUND_HOLD_MS = 3000;

// LIGHT THRESHOLDS 
const float DARK_LUX_THRESHOLD   = 20.0;
const float BRIGHT_LUX_THRESHOLD = 80.0;

//TIMING 
const unsigned long SENSOR_PERIOD_MS = 2000;

//  GLOBAL STATE 
WebServer server(80);
DHTesp dht;

bool autoMode = true;

bool fanState = false;
bool lightState = false;
bool led1State = false;
bool led2State = false;
bool buzzerState = false;

bool cryLatched = false;
unsigned long soundHighStart = 0;
unsigned long lastSensorRead = 0;

float temperature = NAN;
float humidity    = NAN;
float lux         = NAN;
int soundRaw      = 0;

uint8_t bhAddr = 0;
bool bhReady = false;

// HELPER
bool checkAuth() {
  if (!server.authenticate(DASH_USER, DASH_PASS)) {
    server.requestAuthentication();
    return false;
  }
  return true;
}

// BH1750 HELPERS 
bool detectBH1750() {
  const uint8_t addrs[2] = {0x23, 0x5C};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(addrs[i]);
    if (Wire.endTransmission() == 0) {
      bhAddr = addrs[i];
      return true;
    }
  }
  bhAddr = 0;
  return false;
}

bool bhWrite(uint8_t cmd) {
  if (!bhAddr) return false;
  Wire.beginTransmission(bhAddr);
  Wire.write(cmd);
  return Wire.endTransmission() == 0;
}

bool bhRead2(uint16_t &rawOut) {
  if (!bhAddr) return false;

  int n = Wire.requestFrom((int)bhAddr, 2);
  if (n != 2) return false;
  if (Wire.available() < 2) return false;

  rawOut = ((uint16_t)Wire.read() << 8) | (uint16_t)Wire.read();
  return true;
}

bool initBH1750() {
  if (!detectBH1750()) return false;

  bool a = bhWrite(0x01); delay(10); // power on
  bool b = bhWrite(0x07); delay(10); // reset
  bool c = bhWrite(0x10); delay(10); // continuous high-res mode

  return a && b && c;
}

float readBH1750Lux() {
  if (!bhReady) return NAN;

  uint16_t raw = 0;
  if (!bhRead2(raw)) return NAN;

  return raw / 1.2f;
}

//SOUND HELPER 
int readSoundAvg(int samples = 8) {
  long sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogRead(SOUND_ADC_PIN);
    delayMicroseconds(200);
  }
  return (int)(sum / samples);
}

// OUTPUT CONTROL 
void applyOutputs() {
  digitalWrite(PIN_FAN,   fanState ? HIGH : LOW);
  digitalWrite(PIN_LIGHT, lightState ? HIGH : LOW);

  bool finalLed1   = led1State;
  bool finalLed2   = led2State || cryLatched;
  bool finalBuzzer = buzzerState || cryLatched;

  digitalWrite(PIN_LED1, finalLed1 ? HIGH : LOW);
  digitalWrite(PIN_LED2, finalLed2 ? HIGH : LOW);
  digitalWrite(PIN_BUZZ, finalBuzzer ? HIGH : LOW);
}

//JSON STATUS
String jsonStatus() {
  String s;
  s.reserve(256);

  s += "{";
  s += "\"autoMode\":";
  s += (autoMode ? "true" : "false");

  s += ",\"fan\":";
  s += (fanState ? "true" : "false");

  s += ",\"light\":";
  s += (lightState ? "true" : "false");

  s += ",\"led1\":";
  s += (led1State ? "true" : "false");

  s += ",\"led2\":";
  s += (led2State ? "true" : "false");

  s += ",\"buzzer\":";
  s += (buzzerState ? "true" : "false");

  s += ",\"cry\":";
  s += (cryLatched ? "true" : "false");

  s += ",\"temp\":";
  s += (isnan(temperature) ? "null" : String(temperature, 1));

  s += ",\"hum\":";
  s += (isnan(humidity) ? "null" : String(humidity, 1));

  s += ",\"lux\":";
  s += (isnan(lux) ? "null" : String(lux, 1));

  s += ",\"sound\":";
  s += String(soundRaw);

  s += "}";
  return s;
}

//SENSOR UPDATE
void updateRealSensors() {
  if (millis() - lastSensorRead < SENSOR_PERIOD_MS) return;
  lastSensorRead = millis();

  TempAndHumidity th = dht.getTempAndHumidity();
  if (!isnan(th.temperature) && !isnan(th.humidity)) {
    temperature = th.temperature;
    humidity    = th.humidity;
  }

  float newLux = readBH1750Lux();
  if (!isnan(newLux)) {
    if (newLux < 0) newLux = 0;
    if (newLux > 99999) newLux = 99999;
    lux = newLux;
  }

  soundRaw = readSoundAvg(8);
}

void updateCryDetection() {
  if (soundRaw > SOUND_THRESHOLD) {
    if (soundHighStart == 0) soundHighStart = millis();

    if (!cryLatched && (millis() - soundHighStart >= SOUND_HOLD_MS)) {
      cryLatched = true;
    }
  } else {
    soundHighStart = 0;
  }
}

void updateAutoControl() {
  if (!autoMode) return;

  bool tempBad = (!isnan(temperature) && (temperature < TEMP_MIN || temperature > TEMP_MAX));
  bool humBad  = (!isnan(humidity)    && (humidity < HUM_MIN || humidity > HUM_MAX));

  fanState = tempBad || humBad;

  if (!isnan(lux)) {
    if (lux < DARK_LUX_THRESHOLD) {
      lightState = true;
    } else if (lux > BRIGHT_LUX_THRESHOLD) {
      lightState = false;
    }
  }

  if (cryLatched) {
    lightState = true;
  }
}

//WEB PAGE
const char PAGE[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>Child Monitor Dashboard</title>
  <style>
    body{font-family:Arial;margin:16px;background:#0b1220;color:#e8eefc}
    .card{background:#121c33;border-radius:14px;padding:14px;margin:12px 0;box-shadow:0 6px 18px rgba(0,0,0,.25)}
    .row{display:flex;gap:10px;flex-wrap:wrap;align-items:center}
    .pill{display:inline-block;padding:6px 10px;border-radius:999px;background:#1d2a4d}
    .danger{background:#ff4d4d;color:#081022}
    .big{font-size:22px;font-weight:800}
    .muted{opacity:.85}
    button{border:0;border-radius:12px;padding:12px 14px;font-weight:700;cursor:pointer}
    button:disabled{opacity:.45;cursor:not-allowed}
    .on{background:#2a7fff;color:#081022}
    .off{background:#2b3557;color:#e8eefc}
    .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px}
    .metric{background:#0f1730;border-radius:12px;padding:12px}
    .metricLabel{font-size:13px;opacity:.8}
    .metricVal{font-size:24px;font-weight:800;margin-top:6px}
  </style>
</head>
<body>
  <div class="card">
    <div class="big">Smart Child Monitoring & Comfort Control</div>
    <div class="muted">ESP32-S3 Dashboard</div>
    <div style="margin-top:10px">
      <span class="pill" id="modePill">Mode: ...</span>
      <span class="pill" id="cryPill">Cry: ...</span>
    </div>
  </div>

  <div class="card">
    <div class="grid">
      <div class="metric">
        <div class="metricLabel">Temperature</div>
        <div class="metricVal" id="temp">--</div>
      </div>
      <div class="metric">
        <div class="metricLabel">Humidity</div>
        <div class="metricVal" id="hum">--</div>
      </div>
      <div class="metric">
        <div class="metricLabel">Light (lux)</div>
        <div class="metricVal" id="lux">--</div>
      </div>
      <div class="metric">
        <div class="metricLabel">Sound (raw)</div>
        <div class="metricVal" id="sound">--</div>
      </div>
    </div>
  </div>

  <div class="card">
    <div class="row">
      <button id="autoBtn" class="off" onclick="setAuto(true)">AUTO</button>
      <button id="manBtn" class="off" onclick="setAuto(false)">MANUAL</button>
      <button class="off" onclick="clearCry()">Clear Cry Alert</button>
    </div>

    <div class="row" style="margin-top:12px">
      <button id="fanBtn" class="off" onclick="toggleDev('fan')">FAN</button>
      <button id="lightBtn" class="off" onclick="toggleDev('light')">LIGHT</button>
    </div>

    <div class="row" style="margin-top:12px">
      <button id="led1Btn" class="off" onclick="toggleDev('led1')">LED1</button>
      <button id="led2Btn" class="off" onclick="toggleDev('led2')">LED2</button>
      <button id="buzzerBtn" class="off" onclick="toggleDev('buzzer')">BUZZER</button>
    </div>

    <div class="muted" style="margin-top:10px">
      Fan and Light can be manually controlled only in MANUAL mode.
    </div>
  </div>

<script>
function byId(id){ return document.getElementById(id); }

async function fetchStatus(){
  try{
    const r = await fetch('/status?t=' + Date.now(), {cache:'no-store'});
    const s = await r.json();

    byId('temp').textContent  = (s.temp === null ? '--' : s.temp.toFixed(1) + ' °C');
    byId('hum').textContent   = (s.hum === null ? '--' : s.hum.toFixed(1) + ' %');
    byId('lux').textContent   = (s.lux === null ? '--' : s.lux.toFixed(1));
    byId('sound').textContent = s.sound;

    byId('modePill').textContent = 'Mode: ' + (s.autoMode ? 'AUTO' : 'MANUAL');
    byId('cryPill').textContent  = 'Cry: ' + (s.cry ? 'ALERT' : 'OK');
    byId('cryPill').className    = 'pill ' + (s.cry ? 'danger' : '');

    byId('autoBtn').className = s.autoMode ? 'on' : 'off';
    byId('manBtn').className  = s.autoMode ? 'off' : 'on';

    byId('fanBtn').className = s.fan ? 'on' : 'off';
    byId('fanBtn').textContent = 'FAN: ' + (s.fan ? 'ON' : 'OFF');
    byId('fanBtn').disabled = s.autoMode;

    byId('lightBtn').className = s.light ? 'on' : 'off';
    byId('lightBtn').textContent = 'LIGHT: ' + (s.light ? 'ON' : 'OFF');
    byId('lightBtn').disabled = s.autoMode;

    byId('led1Btn').className = s.led1 ? 'on' : 'off';
    byId('led1Btn').textContent = 'LED1: ' + (s.led1 ? 'ON' : 'OFF');

    byId('led2Btn').className = s.led2 ? 'on' : 'off';
    byId('led2Btn').textContent = 'LED2: ' + (s.led2 ? 'ON' : 'OFF');

    byId('buzzerBtn').className = s.buzzer ? 'on' : 'off';
    byId('buzzerBtn').textContent = 'BUZZER: ' + (s.buzzer ? 'ON' : 'OFF');

  } catch (e) {
    console.log('Status fetch failed', e);
  }
}

async function setAuto(v){
  try{
    await fetch('/set?auto=' + (v ? 1 : 0));
    fetchStatus();
  } catch(e) {}
}

async function toggleDev(which){
  try{
    await fetch('/toggle?dev=' + which);  
    fetchStatus();
  } catch(e) {}
}

async function clearCry(){
  try{
    await fetch('/clearCry');
    fetchStatus();
  } catch(e) {}
}

setInterval(fetchStatus, 1200);
fetchStatus();
</script>
</body>
</html>
)HTML";

//ROUTES
void handleRoot() {
  if (!checkAuth()) return;
  server.send_P(200, "text/html", PAGE);
}

void handleStatus() {
  if (!checkAuth()) return;
  server.send(200, "application/json", jsonStatus());
}

void handleSet() {
  if (!checkAuth()) return;

  if (server.hasArg("auto")) {
    autoMode = (server.arg("auto").toInt() == 1);
  }
  applyOutputs();
  server.send(200, "application/json", jsonStatus());
}

void handleToggle() {
  if (!checkAuth()) return;

  if (server.hasArg("dev")) {
    String d = server.arg("dev");

    if (d == "fan" && !autoMode) {
      fanState = !fanState;
    } else if (d == "light" && !autoMode) {
      lightState = !lightState;
    } else if (d == "led1") {
      led1State = !led1State;
    } else if (d == "led2") {
      led2State = !led2State;
    } else if (d == "buzzer") {
      buzzerState = !buzzerState;
    }
  }

  applyOutputs();
  server.send(200, "application/json", jsonStatus());
}

void handleClearCry() {
  if (!checkAuth()) return;

  cryLatched = false;
  soundHighStart = 0;
  applyOutputs();
  server.send(200, "application/json", jsonStatus());
}

//SETUP 
void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(PIN_FAN, OUTPUT);
  pinMode(PIN_LIGHT, OUTPUT);
  pinMode(PIN_BUZZ, OUTPUT);
  pinMode(PIN_LED1, OUTPUT);
  pinMode(PIN_LED2, OUTPUT);
  pinMode(SOUND_ADC_PIN, INPUT);

  digitalWrite(PIN_FAN, LOW);
  digitalWrite(PIN_LIGHT, LOW);
  digitalWrite(PIN_BUZZ, LOW);
  digitalWrite(PIN_LED1, LOW);
  digitalWrite(PIN_LED2, LOW);

  analogReadResolution(12);
  analogSetPinAttenuation(SOUND_ADC_PIN, ADC_11db);

  dht.setup(PIN_DHT, DHTesp::DHT11);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(100000);
  delay(100);

  Serial.print("BH1750 init: ");
  bhReady = initBH1750();
  if (bhReady) {
    Serial.print("OK at address 0x");
    Serial.println(bhAddr, HEX);
  } else {
    Serial.println("FAIL");
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  if (USE_STATIC_IP) {
    if (!WiFi.config(local_IP, gateway, subnet)) {
      Serial.println("Static IP config failed, using DHCP.");
    }
  }

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  Serial.print("Dashboard: http://");
  Serial.println(WiFi.localIP());

  if (MDNS.begin(MDNS_NAME)) {
    Serial.print("mDNS started: http://");
    Serial.print(MDNS_NAME);
    Serial.println(".local");
  } else {
    Serial.println("mDNS failed to start.");
  }

  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/set", handleSet);
  server.on("/toggle", handleToggle);
  server.on("/clearCry", handleClearCry);
  server.begin();

  applyOutputs();
}

//LOOP
void loop() {
  server.handleClient();
  updateRealSensors();
  updateCryDetection();
  updateAutoControl();
  applyOutputs();
  delay(2);
}