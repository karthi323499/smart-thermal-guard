#include <WiFi.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// ====== 1. YOUR CREDENTIALS (ALL SET) ======
#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define CHAT_ID       "YOUR_TELEGRAM_CHAT_ID"
#define BOT_TOKEN     "YOUR_TELEGRAM_BOT_TOKEN"

// ====== 2. HARDWARE & THRESHOLD SETTINGS ======
#define DHTPIN          4       // NodeMCU ESP-32S pin P4 (GPIO 4)
#define DHTTYPE         DHT22
#define OLED_SDA        21      // NodeMCU ESP-32S pin P21 (GPIO 21)
#define OLED_SCL        22      // NodeMCU ESP-32S pin P22 (GPIO 22)
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64

const float TEMP_LIMIT_C = 37.0;
const unsigned long SENSOR_INTERVAL_MS = 2000;   // Read DHT22 every 2 seconds
const unsigned long ALERT_COOLDOWN_MS  = 60000;  // Wait 60s between Telegram alerts

// ====== 3. OBJECTS ======
DHT dht(DHTPIN, DHTTYPE);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
WebServer server(80);
WiFiClientSecure securedClient;
UniversalTelegramBot bot(BOT_TOKEN, securedClient);

// ====== 4. STATE ======
float currentTemp = 0.0;
float currentHum  = 0.0;
bool hasValidReading = false;
bool oledReady = false;
unsigned long lastReadTime  = 0;
unsigned long lastAlertTime = 0;

// ====== 5. BUILT-IN LIVE WEB DASHBOARD ======
static const char DASHBOARD_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32-S IoT Temperature Monitor</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
      background: #0f172a; color: #f8fafc; padding: 24px;
      display: flex; justify-content: center;
    }
    .wrap { width: 100%; max-width: 520px; }
    h1 { font-size: 1.35rem; text-align: center; margin-bottom: 16px; color: #e2e8f0; }
    .banner {
      text-align: center; font-weight: 700; padding: 12px; border-radius: 10px;
      margin-bottom: 16px; letter-spacing: 0.4px;
    }
    .ok { background: #14532d; color: #86efac; border: 1px solid #22c55e; }
    .alert { background: #7f1d1d; color: #fecaca; border: 1px solid #ef4444; animation: pulse 1.2s infinite; }
    @keyframes pulse { 50% { opacity: 0.78; } }
    .grid { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; margin-bottom: 16px; }
    .card {
      background: #1e293b; border: 1px solid #334155; border-radius: 12px;
      padding: 18px; text-align: center;
    }
    .label { font-size: 0.85rem; color: #94a3b8; margin-bottom: 6px; }
    .value { font-size: 2.2rem; font-weight: 700; }
    .sub { font-size: 0.8rem; color: #94a3b8; margin-top: 6px; }
    .safety {
      display: none; background: #1e293b; border: 2px solid #ef4444;
      border-radius: 12px; padding: 18px;
    }
    .safety h2 { color: #fca5a5; font-size: 1.05rem; margin-bottom: 10px; }
    .safety ul { padding-left: 20px; color: #e2e8f0; line-height: 1.6; font-size: 0.92rem; }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>ESP32-S + DHT22 Live Dashboard</h1>
    <div id="banner" class="banner ok">CONNECTING...</div>

    <div class="grid">
      <div class="card">
        <div class="label">Temperature</div>
        <div id="temp" class="value">--.- &deg;C</div>
        <div class="sub">Limit: <span id="limit">37.0</span> &deg;C</div>
      </div>
      <div class="card">
        <div class="label">Humidity</div>
        <div id="hum" class="value">--.- %</div>
        <div class="sub">Sensor: DHT22 (P4)</div>
      </div>
    </div>

    <div id="safety" class="safety">
      <h2>High Temperature Safety Measures (&gt; 37.0 &deg;C)</h2>
      <ul>
        <li>Turn on cooling fans or air conditioning / ventilation immediately.</li>
        <li>Switch off or unplug non-essential heat-generating equipment.</li>
        <li>Inspect the area and electronics for overheating or fire hazards.</li>
        <li>Move heat-sensitive items or people to a cooler area.</li>
      </ul>
    </div>
  </div>

  <script>
    async function refreshData() {
      try {
        const res = await fetch('/api/data');
        const d = await res.json();
        const banner = document.getElementById('banner');
        const safety = document.getElementById('safety');

        document.getElementById('limit').textContent = d.limit.toFixed(1);
        if (!d.valid) {
          banner.className = 'banner alert';
          banner.textContent = 'WAITING FOR DHT22 SENSOR...';
          return;
        }

        document.getElementById('temp').innerHTML = d.temp.toFixed(1) + ' &deg;C';
        document.getElementById('hum').textContent = d.hum.toFixed(1) + ' %';

        if (d.alert) {
          banner.className = 'banner alert';
          banner.textContent = 'CRITICAL ALERT: TEMPERATURE ABOVE ' + d.limit.toFixed(1) + ' °C';
          safety.style.display = 'block';
        } else {
          banner.className = 'banner ok';
          banner.textContent = 'STATUS: NORMAL';
          safety.style.display = 'none';
        }
      } catch (e) {
        console.error(e);
      }
    }
    refreshData();
    setInterval(refreshData, 2000);
  </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", DASHBOARD_HTML);
}

void handleApiData() {
  bool isAlert = hasValidReading && (currentTemp > TEMP_LIMIT_C);
  String json = "{";
  json += "\"valid\":" + String(hasValidReading ? "true" : "false") + ",";
  json += "\"temp\":" + String(currentTemp, 1) + ",";
  json += "\"hum\":" + String(currentHum, 1) + ",";
  json += "\"limit\":" + String(TEMP_LIMIT_C, 1) + ",";
  json += "\"alert\":" + String(isAlert ? "true" : "false");
  json += "}";
  server.send(200, "application/json", json);
}

void showStartupOLED(const String& line1, const String& line2) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 16);
  display.println(line1);
  display.setCursor(0, 32);
  display.println(line2);
  display.display();
}

void updateOLED(bool isAlert) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(isAlert ? "!! HIGH TEMP ALERT !!" : "ESP32 Temp Monitor");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(0, 18);
  if (hasValidReading) {
    display.print("T: ");
    display.print(currentTemp, 1);
    display.println(" C");
  } else {
    display.println("DHT Err");
  }

  display.setTextSize(1);
  display.setCursor(0, 42);
  display.print("Humidity: ");
  if (hasValidReading) {
    display.print(currentHum, 1);
    display.println(" %");
  } else {
    display.println("--.- %");
  }

  display.setCursor(0, 54);
  display.print("Limit: ");
  display.print(TEMP_LIMIT_C, 1);
  display.print("C | ");
  display.println(isAlert ? "DANGER" : "OK");
  display.display();
}

void sendTelegramAlert() {
  if (WiFi.status() != WL_CONNECTED) return;

  String msg = "HIGH TEMPERATURE ALERT!\n";
  msg += "Temperature: " + String(currentTemp, 1) + " C (Limit: " + String(TEMP_LIMIT_C, 1) + " C)\n";
  msg += "Humidity: " + String(currentHum, 1) + " %\n\n";
  msg += "Safety Measures:\n";
  msg += "1. Turn on cooling / ventilation immediately.\n";
  msg += "2. Shut down non-essential heat-generating devices.\n";
  msg += "3. Inspect the area for overheating or fire hazards.";

  if (bot.sendMessage(CHAT_ID, msg, "")) {
    Serial.println("Telegram alert sent!");
  } else {
    Serial.println("Failed to send Telegram alert.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  dht.begin();

  // Initialize I2C OLED on P21 (SDA) and P22 (SCL)
  Wire.begin(OLED_SDA, OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledReady) {
    oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3D);
  }
  if (!oledReady) {
    Serial.println("OLED not found at 0x3C or 0x3D. Check P21 (SDA) / P22 (SCL) wiring.");
  }

  showStartupOLED("Connecting Wi-Fi...", WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 20000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi connected!");
    Serial.print("Dashboard URL: http://");
    Serial.println(WiFi.localIP());
    showStartupOLED("Wi-Fi Connected!", WiFi.localIP().toString());
    delay(2000);
  } else {
    Serial.println("\nWi-Fi failed. Make sure hotspot 'karthi' is ON and set to 2.4GHz.");
    showStartupOLED("Wi-Fi Failed!", "Check 2.4GHz creds");
    delay(2000);
  }

  securedClient.setInsecure(); // Allow HTTPS to api.telegram.org

  server.on("/", handleRoot);
  server.on("/api/data", handleApiData);
  server.begin();
  Serial.println("Web dashboard started.");

  if (WiFi.status() == WL_CONNECTED) {
    String startMsg = "ESP32-S Temp Monitor Online!\nDashboard: http://" + WiFi.localIP().toString();
    bot.sendMessage(CHAT_ID, startMsg, "");
  }
}

void loop() {
  server.handleClient();

  if (millis() - lastReadTime >= SENSOR_INTERVAL_MS) {
    lastReadTime = millis();

    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (isnan(t) || isnan(h)) {
      Serial.println("Failed to read from DHT22 on P4! Check wiring.");
      hasValidReading = false;
      updateOLED(false);
      return;
    }

    hasValidReading = true;
    currentTemp = t;
    currentHum  = h;
    bool isAlert = (currentTemp > TEMP_LIMIT_C);

    updateOLED(isAlert);
    Serial.printf("Temp: %.1f C | Humidity: %.1f %% | Status: %s\n",
                  currentTemp, currentHum, isAlert ? "ALERT (>37C)" : "NORMAL");

    if (isAlert && (lastAlertTime == 0 || millis() - lastAlertTime >= ALERT_COOLDOWN_MS)) {
      lastAlertTime = millis();
      sendTelegramAlert();
    }
  }
}