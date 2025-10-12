#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_GFX.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// PCA9548A I2C multiplexer address
#define TCAADDR 0x70

// Buzzer pin
#define BUZZER_PIN 4

// WiFi credentials
const char* ssid = "Hotspot";
const char* password = "88888888";

// Google Sheets Web App URL
const char* serverName = "https://script.google.com/macros/s/AKfycbwlXSPlpB62CalGIQGYrbGMHEk9ydQm-2b0GndrV7-i2b5VxJQ-2bE746t1kpQ74cYuYg/exec";

Adafruit_MPU6050 mpu;
float roll[6], pitch[6];

void tcaSelect(uint8_t i) {
  if (i > 7) return;
  Wire.beginTransmission(TCAADDR);
  Wire.write(1 << i);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();

  // Setup buzzer
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // Setup OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("SSD1306 allocation failed");
    for (;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("Starting...");
  display.display();

  // WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  display.clearDisplay();
  display.setCursor(0,0);
  display.println("WiFi Connected!");
  display.display();

  // Init each MPU sensor
  for (int i = 0; i < 6; i++) {
    uint8_t channel;
    if (i == 0) channel = 0;   // MPU on CH0
    else if (i == 1) channel = 1;
    else if (i == 2) channel = 2;
    else if (i == 3) channel = 3;
    else if (i == 4) channel = 6;
    else channel = 7;

    tcaSelect(channel);
    if (!mpu.begin()) {
      Serial.print("Failed to find MPU on channel ");
      Serial.println(channel);
    } else {
      Serial.print("MPU initialized on channel ");
      Serial.println(channel);
    }
  }
}

void loop() {
  bool wrongPosture = false;
  String wrongMPUs = "";

  for (int i = 0; i < 6; i++) {
    uint8_t channel;
    if (i == 0) channel = 0;
    else if (i == 1) channel = 1;
    else if (i == 2) channel = 2;
    else if (i == 3) channel = 3;
    else if (i == 4) channel = 6;
    else channel = 7;

    tcaSelect(channel);
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    pitch[i] = atan2(a.acceleration.y, sqrt(a.acceleration.x * a.acceleration.x + a.acceleration.z * a.acceleration.z)) * 180 / PI;
    roll[i]  = atan2(-a.acceleration.x, a.acceleration.z) * 180 / PI;

    Serial.print("MPU");
    Serial.print(i);
    Serial.print(" -> Pitch: ");
    Serial.print(pitch[i]);
    Serial.print(" | Roll: ");
    Serial.println(roll[i]);

    // Posture condition
    if ((i == 0 || i == 1) && (abs(roll[i]) > 20)) {
      wrongPosture = true;
      wrongMPUs += "MPU" + String(i) + " ";
    }
    else if (i > 1 && (abs(roll[i]) > 60)) {
      wrongPosture = true;
      wrongMPUs += "MPU" + String(i) + " ";
    }
  }

  // Control buzzer + OLED
  if (wrongPosture) {
    tone(BUZZER_PIN, 2000); // beep
    display.clearDisplay();
    display.setCursor(0,0);
    display.setTextSize(1);
    display.println("Wrong Posture!");
    display.print("Check: ");
    display.println(wrongMPUs);
    display.display();
  } else {
    noTone(BUZZER_PIN);
    display.clearDisplay();
    display.setCursor(0,0);
    display.setTextSize(1);
    display.println("Posture OK");
    display.display();
  }

  // Send to Google Sheets
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;

    // Build URL with correct parameter names (Apps Script expects chX_roll, chX_pitch)
    String url = String(serverName) + "?";
    url += "ch0_roll=" + String(roll[0], 2) + "&ch0_pitch=" + String(pitch[0], 2);
    url += "&ch1_roll=" + String(roll[1], 2) + "&ch1_pitch=" + String(pitch[1], 2);
    url += "&ch2_roll=" + String(roll[2], 2) + "&ch2_pitch=" + String(pitch[2], 2);
    url += "&ch3_roll=" + String(roll[3], 2) + "&ch3_pitch=" + String(pitch[3], 2);
    url += "&ch6_roll=" + String(roll[4], 2) + "&ch6_pitch=" + String(pitch[4], 2);
    url += "&ch7_roll=" + String(roll[5], 2) + "&ch7_pitch=" + String(pitch[5], 2);

    Serial.println("Sending URL: ");
    Serial.println(url);  // Debug print full request

    http.begin(url.c_str());
    int httpCode = http.GET();
    if (httpCode > 0) {
      Serial.println("Data sent to Google Sheet!");
    } else {
      Serial.print("Error sending data. HTTP code: ");
      Serial.println(httpCode);
    }
    http.end();
  }

  delay(1000);
}
