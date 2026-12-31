#include <WiFi.h>
#include <WiFiManager.h>
#include <Firebase_ESP_Client.h>
#include "time.h"
#include <Preferences.h>

#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// Copy config.example.h to config.h and fill in your credentials
#include "config.h"

// =====================
// PIN DEFINITIONS
// =====================
#define LED1_PIN     4
#define LED2_PIN     5
#define RESET_BUTTON 14

// ULN2003A stepper motor driver pins
const int IN1 = 18;
const int IN2 = 19;
const int IN3 = 21;
const int IN4 = 22;

// =====================
// FIREBASE & STATE
// =====================
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

Preferences preferences;

int photoIndex = 1;
int lastPhotoIndex = 1;
int speedVal = 20;
bool ledState = true;
bool calibrate = false;

bool slideMode = false;
int slideInterval = 60;
unsigned long slideTimer = 0;

unsigned long lastCheck = 0;

// =====================
// CONSTANTS
// =====================
const int STEP_ANGLE = 512; // Steps per prism face (4096 / 8 faces)
const int MAX_INDEX  = 8;

// =====================
// WIFI CONNECT
// =====================
void connectWiFi() {
  WiFi.mode(WIFI_STA);

  // Prevent WiFiManager from writing repeatedly to flash
  WiFi.persistent(false);
  WiFi.setSleep(false);

  WiFiManager wm;
  bool res = wm.autoConnect(SETUP_AP_NAME);

  if (!res) {
    Serial.println("[WIFI] Connection failed. Restarting...");
    ESP.restart();
  }

  Serial.print("[WIFI] Connected. IP: ");
  Serial.println(WiFi.localIP());
}

// =====================
// NTP TIME SYNC
// =====================
void syncTime() {
  configTime(TIMEZONE_OFFSET_SEC, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("[NTP] Syncing time");
  time_t now = time(nullptr);
  int retry = 0;
  while (now < 1700000000 && retry < 20) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
    retry++;
  }
  Serial.println("\n[NTP] Time synced.");
}

// =====================
// STEPPER MOTOR CONTROL
// =====================
void rotateMotor(int totalSteps, int speed, bool clockwise) {
  int stepDelayUs = map(speed, 1, 100, 3000, 850);
  for (int i = 0; i < totalSteps; i++) {
    int phase = clockwise ? (i % 8) : (7 - (i % 8));
    switch (phase) {
      case 0: digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  digitalWrite(IN3, LOW);  digitalWrite(IN4, LOW);  break;
      case 1: digitalWrite(IN1, HIGH); digitalWrite(IN2, HIGH); digitalWrite(IN3, LOW);  digitalWrite(IN4, LOW);  break;
      case 2: digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); digitalWrite(IN3, LOW);  digitalWrite(IN4, LOW);  break;
      case 3: digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  break;
      case 4: digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW);  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  break;
      case 5: digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW);  digitalWrite(IN3, HIGH); digitalWrite(IN4, HIGH); break;
      case 6: digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW);  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); break;
      case 7: digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); break;
    }
    delayMicroseconds(stepDelayUs);
    yield();
  }
  // De-energize coils after rotation to prevent overheating
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW); digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

// =====================
// SETUP
// =====================
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[SYSTEM] Boot start");

  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(RESET_BUTTON, INPUT_PULLUP);

  // Restore last known prism face from non-volatile memory
  preferences.begin("mbox_ram", false);
  photoIndex = preferences.getInt("savedIndex", 1);
  lastPhotoIndex = photoIndex;

  Serial.print("[NVS] Restored index: ");
  Serial.println(photoIndex);

  connectWiFi();
  syncTime();

  config.database_url = DATABASE_URL;
  config.signer.tokens.legacy_token = DATABASE_SECRET;
  config.timeout.serverResponse = 10 * 1000;
  config.timeout.socketConnection = 10 * 1000;
  delay(2000);

  Firebase.begin(&config, NULL);
  Firebase.reconnectWiFi(true);
  Serial.println("[FIREBASE] Initialized");

  if (Firebase.ready()) {
    Firebase.RTDB.setInt(&fbdo, "/device/photoIndex", photoIndex);
    Serial.println("[FIREBASE] Initial index synced from NVS.");
  }

  slideTimer = millis();
}

// =====================
// LOOP
// =====================
void loop() {

  // Hold reset button for 3s to clear Wi-Fi credentials and reset index to 1
  if (digitalRead(RESET_BUTTON) == LOW) {
    Serial.println("[RESET] Button pressed, holding...");
    unsigned long pressTime = millis();
    unsigned long lastBlinkTime = 0;
    bool blinkState = LOW;
    bool resetTriggered = false;

    while (digitalRead(RESET_BUTTON) == LOW) {
      if (millis() - lastBlinkTime > 500) {
        lastBlinkTime = millis();
        blinkState = !blinkState;
        digitalWrite(LED1_PIN, blinkState);
        digitalWrite(LED2_PIN, blinkState);
      }
      if (millis() - pressTime > 3000) {
        Serial.println("\n[WIFI RESET] Clearing settings and restarting...");
        resetTriggered = true;
        break;
      }
      delay(50);
    }

    digitalWrite(LED1_PIN, LOW);
    digitalWrite(LED2_PIN, LOW);

    if (resetTriggered) {
      preferences.putInt("savedIndex", 1);
      WiFiManager wm;
      wm.resetSettings();
      delay(1000);
      ESP.restart();
    } else {
      digitalWrite(LED1_PIN, ledState);
      digitalWrite(LED2_PIN, ledState);
    }
  }

  // Poll Firebase state every 1s
  if (Firebase.ready() && millis() - lastCheck > 1000) {
    lastCheck = millis();

    if (Firebase.RTDB.getJSON(&fbdo, "/device")) {
      FirebaseJson &json = fbdo.jsonObject();
      FirebaseJsonData jsonData;

      json.get(jsonData, "photoIndex");
      if (jsonData.success) photoIndex = jsonData.intValue;

      json.get(jsonData, "speed");
      if (jsonData.success) speedVal = jsonData.intValue;

      json.get(jsonData, "led");
      if (jsonData.success) ledState = jsonData.boolValue;

      json.get(jsonData, "calibrate");
      if (jsonData.success) calibrate = jsonData.boolValue;

      json.get(jsonData, "slideMode");
      if (jsonData.success) slideMode = jsonData.boolValue;

      json.get(jsonData, "slideInterval");
      if (jsonData.success) slideInterval = jsonData.intValue;

      // Calibration: return to face 1
      if (calibrate) {
        Serial.println("\n[CALIBRATE] Homing to face 1...");
        int targetIndex = 1;
        int diff = targetIndex - lastPhotoIndex;
        if (diff < 0) diff += MAX_INDEX;
        int steps = diff * STEP_ANGLE;

        rotateMotor(steps, speedVal, true);

        photoIndex = 1;
        lastPhotoIndex = 1;
        slideTimer = millis();

        preferences.putInt("savedIndex", 1);
        // Clear local flag immediately to prevent re-trigger loop
        calibrate = false;

        if (Firebase.ready()) {
          Firebase.RTDB.setInt(&fbdo, "/device/photoIndex", 1);
          Firebase.RTDB.setBool(&fbdo, "/device/calibrate", false);
        }
        Serial.println("[CALIBRATE] Done.");
      }

      // Manual face rotation via shortest path
      if (photoIndex != lastPhotoIndex && !calibrate) {
        Serial.println("\n[MOTOR] Rotating to new index...");
        int diff = photoIndex - lastPhotoIndex;
        bool clockwise = true;

        if (diff > MAX_INDEX / 2) { diff = diff - MAX_INDEX; }
        else if (diff < -MAX_INDEX / 2) { diff = diff + MAX_INDEX; }

        if (diff < 0) {
          clockwise = false;
          diff = -diff;
        }

        int steps = diff * STEP_ANGLE;
        rotateMotor(steps, speedVal, clockwise);

        lastPhotoIndex = photoIndex;
        slideTimer = millis();

        preferences.putInt("savedIndex", photoIndex);
        Serial.print("[NVS] Saved index: ");
        Serial.println(photoIndex);
      }

      digitalWrite(LED1_PIN, ledState);
      digitalWrite(LED2_PIN, ledState);
    }
  }

  // Automatic slideshow mode
  if (slideMode && !calibrate) {
    if (millis() - slideTimer >= ((unsigned long)slideInterval * 1000)) {
      slideTimer = millis();

      int nextIndex = photoIndex + 1;
      int steps = STEP_ANGLE;

      // Skip standby face (8) when cycling from face 7 to face 1
      if (photoIndex == 7) {
        nextIndex = 1;
        steps = STEP_ANGLE * 2;
        Serial.println("\n[SLIDESHOW] Cycling 7 -> 1 (skipping standby face).");
      } else if (nextIndex > MAX_INDEX) {
        nextIndex = 1;
      }

      rotateMotor(steps, speedVal, true);

      photoIndex = nextIndex;
      lastPhotoIndex = nextIndex;
      preferences.putInt("savedIndex", photoIndex);

      if (Firebase.ready()) {
        Firebase.RTDB.setInt(&fbdo, "/device/photoIndex", nextIndex);
        Serial.println("[SLIDESHOW] Updated index in Firebase.");
      }
    }
  } else {
    if (!slideMode) {
      slideTimer = millis();
    }
  }

  delay(20);
}