#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include "MPU6050.h"

#define TCA_ADDR 0x70
#define BUZZER_PIN 4   // Passive buzzer on GPIO4

// WiFi credentials
const char* ssid = "Hotspot";
const char* password = "88888888";

// Google Script Web App URL
String GOOGLE_SCRIPT_URL = "https://script.google.com/macros/s/AKfycbwlXSPlpB62CalGIQGYrbGMHEk9ydQm-2b0GndrV7-i2b5VxJQ-2bE746t1kpQ74cYuYg/exec";

MPU6050 mpu;

// Select PCA9548A channel
void tcaSelect(uint8_t channel) {
  if (channel > 7) return;
  Wire.beginTransmission(TCA_ADDR);
  Wire.write(1 << channel);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();

  pinMode(BUZZER_PIN, OUTPUT);
  noTone(BUZZER_PIN); // buzzer off initially

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  Serial.println(WiFi.localIP());

  // Initialize IMUs
  int channels[] = {0, 1, 2, 3, 6, 7};
  for (int i = 0; i < 6; i++) {
    tcaSelect(channels[i]);
    mpu.initialize();
    if (!mpu.testConnection()) {
      Serial.print("MPU not found on CH");
      Serial.println(channels[i]);
    }
  }
}

void loop() {
  int channels[] = {0, 1, 2, 3, 6, 7};
  float roll[6], pitch[6];

  bool buzzerActive = false;

  // Read IMUs
  for (int i = 0; i < 6; i++) {
    tcaSelect(channels[i]);

    int16_t axRaw, ayRaw, azRaw;
    mpu.getAcceleration(&axRaw, &ayRaw, &azRaw);

    float ax = axRaw / 16384.0;
    float ay = ayRaw / 16384.0;
    float az = azRaw / 16384.0;

    roll[i]  = atan2(ay, az) * 180.0 / PI;
    pitch[i] = atan2(-ax, sqrt(ay * ay + az * az)) * 180.0 / PI;

    Serial.print("CH"); Serial.print(channels[i]);
    Serial.print(" -> Roll: "); Serial.print(roll[i]);
    Serial.print(" Pitch: "); Serial.println(pitch[i]);

    // Check buzzer conditions
    if (i == 0 || i == 1) {
      if (abs(roll[i]) > 20) buzzerActive = true;
    } else {
      if (abs(roll[i]) > 60) buzzerActive = true;
    }
  }

  // Control buzzer (beep if out of limits)
  if (buzzerActive) {
    tone(BUZZER_PIN, 1000, 200); // 1kHz beep for 200ms
    delay(200);                  // wait between beeps
    Serial.println("⚠️ Buzzer Beeping: Roll out of safe limits!");
  } else {
    noTone(BUZZER_PIN);          // stop sound
  }

  // Build URL with parameters
  String url = GOOGLE_SCRIPT_URL + 
    "?ch0_roll=" + String(roll[0]) + "&ch0_pitch=" + String(pitch[0]) +
    "&ch1_roll=" + String(roll[1]) + "&ch1_pitch=" + String(pitch[1]) +
    "&ch2_roll=" + String(roll[2]) + "&ch2_pitch=" + String(pitch[2]) +
    "&ch3_roll=" + String(roll[3]) + "&ch3_pitch=" + String(pitch[3]) +
    "&ch6_roll=" + String(roll[4]) + "&ch6_pitch=" + String(pitch[4]) +
    "&ch7_roll=" + String(roll[5]) + "&ch7_pitch=" + String(pitch[5]);

  // Send HTTP GET
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(url);
    int httpCode = http.GET();

    if (httpCode > 0) {
      String payload = http.getString();
      Serial.println("Google Response: " + payload);
    } else {
      Serial.println("Error sending data");
    }
    http.end();
  } else {
    Serial.println("WiFi Disconnected!");
  }

  Serial.println("--------------------------");
  delay(1000); // log every 1 sec (beep timing is already inside)
}
