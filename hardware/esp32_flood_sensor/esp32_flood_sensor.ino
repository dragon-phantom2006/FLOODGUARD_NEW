
/*
  FLOODGUARD - FOUR LEVEL FLOOD DETECTION SYSTEM

  Hardware:
  1. ESP32
  2. Four Float Switches
  3. 16x2 I2C LCD

  Alert levels:
  0 = Normal
  1 = Tide Alert
  2 = Yellow Level
  3 = Orange Level
  4 = Red Level

  Switch wiring:
  GPIO pin <----> Float Switch <----> GND

  Uses INPUT_PULLUP:
  HIGH = Switch activated
  LOW  = Switch inactive
*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ==========================================
// 1. WIFI CONFIGURATION
// ==========================================

const char* WIFI_SSID = "";
const char* WIFI_PASSWORD = "";

// ==========================================
// 2. FLOODGUARD BACKEND CONFIGURATION
// ==========================================

// Use your computer's LAN IPv4 address.
// Example: http://192.168.1.20:5000/api/v1/telemetry

const char* API_URL =
  "http://YOUR LAN ADDRESS:5000/api/v1/telemetry";

const char* SENSOR_ID = "";

const char* DEVICE_KEY = "";

// ==========================================
// 3. FLOAT SWITCH GPIO PINS
// ==========================================

// Bottom to top order:
// Tide -> Yellow -> Orange -> Red

#define TIDE_PIN    13
#define YELLOW_PIN  14
#define ORANGE_PIN  27
#define RED_PIN     26

const int SWITCH_PINS[4] = {
  TIDE_PIN,
  YELLOW_PIN,
  ORANGE_PIN,
  RED_PIN
};

// ==========================================
// 4. LCD CONFIGURATION
// ==========================================

#define LCD_SDA 21
#define LCD_SCL 22

#define LCD_ADDRESS 0x27

LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);

// Change to 0x3F if your LCD uses that address.

// ==========================================
// 5. TIMING CONFIGURATION
// ==========================================

unsigned long lastPostAt = 0;

const unsigned long POST_INTERVAL = 5000;

// ==========================================
// 6. GLOBAL VARIABLES
// ==========================================

int currentLevel = 0;
int lastDisplayedLevel = -1;

// Switch reading stabilization
const int SAMPLE_COUNT = 5;
const int SAMPLE_DELAY = 5;

// ==========================================
// 7. READ FLOAT SWITCHES
// ==========================================

int readSwitchLevel() {

  int activeLevel = 0;

  for (int i = 0; i < 4; i++) {

    int activeSamples = 0;

    for (int j = 0; j < SAMPLE_COUNT; j++) {

      // REVERSED ACTIVATION LOGIC:
      // HIGH = Switch activated
      // LOW  = Switch inactive

      if (digitalRead(SWITCH_PINS[i]) == HIGH) {
        activeSamples++;
      }

      delay(SAMPLE_DELAY);
    }

    // Consider switch active if most samples are HIGH.

    bool switchActive = (activeSamples >= 3);

    if (switchActive) {

      // Highest active switch wins.

      activeLevel = i + 1;
    }
  }

  return activeLevel;
}

// ==========================================
// 8. ALERT STATUS
// ==========================================

const char* getStatus(int level) {

  switch (level) {

    case 1:
      return "Tide Alert";

    case 2:
      return "Yellow Level";

    case 3:
      return "Orange Level";

    case 4:
      return "Red Level";

    default:
      return "Normal";
  }
}

// ==========================================
// 9. LCD DISPLAY
// ==========================================

void updateLCD(int level) {

  if (level == lastDisplayedLevel) {
    return;
  }

  lastDisplayedLevel = level;

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print(getStatus(level));

  lcd.setCursor(0, 1);

  switch (level) {

    case 1:
      lcd.print("Stay alert");
      break;

    case 2:
      lcd.print("Stay prepared");
      break;

    case 3:
      lcd.print("Prepare to move");
      break;

    case 4:
      lcd.print("EVACUATE NOW");
      break;

    default:
      lcd.print("No switch active");
      break;
  }
}

// ==========================================
// 10. WIFI CONNECTION
// ==========================================

void connectWiFi() {

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.println();
  Serial.println("Connecting to WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long startAttempt = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startAttempt < 15000
  ) {

    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("WiFi Connected!");

    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println();
    Serial.println("WiFi Connection Failed!");
  }
}

// ==========================================
// 11. SEND DATA TO FLOODGUARD
// ==========================================

void sendTelemetry(int level) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("WiFi disconnected. Skipping upload.");

    return;
  }

  HTTPClient http;

  http.begin(API_URL);

  http.setTimeout(5000);

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  http.addHeader(
    "X-Device-Key",
    DEVICE_KEY
  );

  // Physical float switches determine the alert.
  // No separate water-depth sensor is installed.

  float waterLevel = 0.0;

  String jsonData = "{";

  jsonData += "\"sensor_id\":\"";
  jsonData += SENSOR_ID;
  jsonData += "\",";

  jsonData += "\"water_level_m\":";
  jsonData += String(waterLevel, 3);
  jsonData += ",";

  jsonData += "\"switch_level\":";
  jsonData += String(level);

  jsonData += "}";

  Serial.println();
  Serial.println("Sending FloodGuard Telemetry:");

  Serial.println(jsonData);

  int responseCode = http.POST(jsonData);

  if (responseCode > 0) {

    Serial.print("HTTP Response: ");
    Serial.println(responseCode);

    Serial.print("Server Response: ");
    Serial.println(http.getString());

  } else {

    Serial.print("HTTP Error: ");
    Serial.println(http.errorToString(responseCode));
  }

  http.end();
}

// ==========================================
// 12. SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println("==============================");
  Serial.println(" FLOODGUARD SYSTEM STARTING");
  Serial.println("==============================");

  // Configure float switches.

  for (int i = 0; i < 4; i++) {

    pinMode(SWITCH_PINS[i], INPUT_PULLUP);
  }

  // Initialize I2C LCD.

  Wire.begin(LCD_SDA, LCD_SCL);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("FLOODGUARD");

  lcd.setCursor(0, 1);
  lcd.print("Starting System");

  delay(2000);

  // Connect WiFi.

  connectWiFi();

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("System Ready");

  delay(1000);

  Serial.println("System Initialized!");
}

// ==========================================
// 13. MAIN LOOP
// ==========================================

void loop() {

  // Read the highest active float switch.

  currentLevel = readSwitchLevel();

  // Update LCD immediately when state changes.

  updateLCD(currentLevel);

  // Display current status in Serial Monitor.

  Serial.print("Current Status: ");
  Serial.print(getStatus(currentLevel));

  Serial.print(" | Switch Level: ");
  Serial.println(currentLevel);

  // Send telemetry every 5 seconds.

  if (millis() - lastPostAt >= POST_INTERVAL) {

    lastPostAt = millis();

    connectWiFi();

    sendTelemetry(currentLevel);
  }

  delay(100);
}
