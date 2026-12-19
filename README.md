# Smart Thermal Guard
## Low-Cost Thermal Monitoring System

Smart Thermal Guard is an ESP32-based IoT prototype for monitoring temperature and humidity. It reads data from a DHT22 sensor, displays readings on an OLED screen, hosts a live web dashboard, and sends a Telegram notification when the configured temperature threshold is exceeded.

### Features
- Temperature and humidity monitoring using DHT22
- ESP32-hosted web dashboard with live readings
- OLED display for local status and sensor values
- High-temperature status indication
- Telegram notification when temperature exceeds the configured limit
- Alert cooldown to reduce repeated notifications

### Hardware
- ESP32 development board
- DHT22 temperature and humidity sensor
- 128 × 64 SSD1306 I2C OLED display
- Jumper wires and suitable USB power supply

### Pin connections

| Module | Signal | ESP32 GPIO |
|---|---|---:|
| DHT22 | DATA | 4 |
| OLED | SDA | 21 |
| OLED | SCL | 22 |
| DHT22 | VCC / GND | Connect according to the sensor module specifications |
| OLED | VCC / GND | Connect according to the display module specifications |

Use the correct voltage and wiring guidance for your exact modules. A pull-up resistor may be required by some DHT22 sensor configurations.

### Software requirements
Install the Arduino IDE and the ESP32 board package. Install these libraries through the Arduino IDE Library Manager where available:
- Adafruit GFX Library
- Adafruit SSD1306
- DHT sensor library (Adafruit)
- UniversalTelegramBot

The ESP32 `WiFi`, `WebServer`, `WiFiClientSecure`, and `Wire` libraries are supplied with the ESP32 Arduino core.

### Configuration
Open `Smart_Thermal_Guard.ino` and replace the placeholder values near the top of the file:
- `YOUR_WIFI_SSID`
- `YOUR_WIFI_PASSWORD`
- `YOUR_TELEGRAM_CHAT_ID`
- `YOUR_TELEGRAM_BOT_TOKEN`

**Security:** Never commit real Wi-Fi passwords, Telegram bot tokens, chat IDs, or other credentials to a public repository. If a real token or password has already been shared, rotate it before using the project again.

### Upload and run
1. Open `Smart_Thermal_Guard.ino` in Arduino IDE.
2. Select your ESP32 board and the correct serial port.
3. Install the required libraries.
4. Enter your own credentials locally in the sketch.
5. Upload the sketch to the ESP32.
6. Open Serial Monitor at `115200` baud.
7. Connect your phone or computer to the same Wi-Fi network as the ESP32.
8. Open the dashboard URL printed in Serial Monitor.

The current sketch uses a fixed temperature threshold of **37.0 °C** and reads the DHT22 approximately every **2 seconds**. Telegram alerts have a **60-second cooldown**.

### Dashboard API
The firmware provides:
- `/` — web dashboard
- `/api/data` — JSON data containing validity, temperature, humidity, threshold, and alert status

### Notes and limitations
- The dashboard is hosted on the ESP32 and is normally reachable only from devices that can access the same local network.
- The current threshold is defined in the firmware; it is not adjustable from the webpage.
- Telegram notifications require valid bot configuration and internet connectivity.
- This is an educational prototype, not a certified safety or fire-protection system.

### Project structure
```text
smart-thermal-guard/
├── Smart_Thermal_Guard.ino
├── README.md
└── .gitignore
```

### License
Add a license if you want others to reuse or modify this project. For example, the MIT License is a common option; choose a license that matches your intentions.
