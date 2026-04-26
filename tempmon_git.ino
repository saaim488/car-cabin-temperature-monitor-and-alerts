#define BLYNK_TEMPLATE_ID "blynktempid"
#define BLYNK_TEMPLATE_NAME "Cabin Safety System"
#define BLYNK_AUTH_TOKEN "blynkauthtoken"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <DHT.h>

// WiFi
char ssid[] = "your wifi";
char pass[] = "password";

// DHT Sensor
#define DHTPIN D2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Pins
#define PIR_PIN D5
#define FAN_PIN D6   // L298N IN1

BlynkTimer timer;

// Variables
float prevTemp = 0;
bool firstReading = true;

float ratePerSec = 0;
float timeTo45 = 9999;
float predictedTemp = 0;

bool warning42Sent = false;
bool critical45Sent = false;
bool fastAlertSent = false;

int lastMotionState = LOW;

void sendData()
{
  float temp = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temp) || isnan(humidity)) {
    Serial.println("DHT read failed");
    return;
  }

  // Fan control using L298N
  if (temp >= 45) {
    digitalWrite(FAN_PIN, HIGH);   // Fan ON
  } else {
    digitalWrite(FAN_PIN, LOW);    // Fan OFF
  }

  // Rate calculation
  if (firstReading) {
    prevTemp = temp;
    firstReading = false;
  }

  float diff = temp - prevTemp;
  prevTemp = temp;

  if (diff < 0) diff = 0;

  ratePerSec = diff / 2.0;
  if (ratePerSec > 0.5) ratePerSec = 0.5;

  // Time to reach 45°C
  if (ratePerSec > 0 && temp < 45) {
    timeTo45 = (45 - temp) / ratePerSec;
    if (timeTo45 > 9999) timeTo45 = 9999;
  } else if (temp >= 45) {
    timeTo45 = 0;
  } else {
    timeTo45 = 9999;
  }

  // Predicted temperature
  float humidityContrib = max(0.0f, humidity - 40.0f);
  predictedTemp = temp + (ratePerSec * 120) + (0.005 * humidityContrib);

  if (predictedTemp > 75) predictedTemp = 75;
  if (predictedTemp < temp) predictedTemp = temp;

  // Risk level
  int riskLevel;
  String riskText;

  if (temp < 35) {
    riskLevel = 0;
    riskText = "SAFE";
  } else if (temp < 45) {
    riskLevel = 1;
    riskText = "WARNING";
  } else {
    riskLevel = 2;
    riskText = "DANGER";
  }

  // PIR motion alert
  int motion = digitalRead(PIR_PIN);

  if (motion == HIGH && lastMotionState == LOW) {
    Blynk.logEvent("motion_alert", "Motion detected in cabin!");
  }

  lastMotionState = motion;

  // 42°C warning alert
  if (temp >= 42 && temp < 45 && !warning42Sent) {
    Blynk.logEvent("temp_warning", "Temperature crossed 42°C!");
    warning42Sent = true;
  }

  if (temp < 40) {
    warning42Sent = false;
  }

  // 45°C critical alert
  if (temp >= 45 && !critical45Sent) {
    Blynk.logEvent("critical_temp", "CRITICAL: Temperature crossed 45°C!");
    critical45Sent = true;
  }

  if (temp < 42) {
    critical45Sent = false;
  }

  // Fast heating alert
  if (timeTo45 > 0 && timeTo45 < 60 && temp < 45) {
    if (!fastAlertSent) {
      Blynk.logEvent("fast_heat", "Cabin heating fast!");
      fastAlertSent = true;
    }
  } else {
    fastAlertSent = false;
  }

  // Send data to Blynk
  Blynk.virtualWrite(V0, temp);
  Blynk.virtualWrite(V1, riskLevel);
  Blynk.virtualWrite(V2, ratePerSec);
  Blynk.virtualWrite(V3, motion);
  Blynk.virtualWrite(V4, humidity);
  Blynk.virtualWrite(V5, predictedTemp);
  Blynk.virtualWrite(V6, timeTo45);
  Blynk.virtualWrite(V7, riskText);

  // Serial monitor
  Serial.println("===== STATUS =====");
  Serial.print("Temperature: ");
  Serial.println(temp);

  Serial.print("Humidity: ");
  Serial.println(humidity);

  Serial.print("Fan: ");
  Serial.println(temp >= 45 ? "ON" : "OFF");

  Serial.print("Motion: ");
  Serial.println(motion);

  Serial.print("Risk: ");
  Serial.println(riskText);

  Serial.println("==================");
}

void setup()
{
  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);
  pinMode(FAN_PIN, OUTPUT);

  digitalWrite(FAN_PIN, LOW);

  dht.begin();

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  timer.setInterval(2000L, sendData);
}

void loop()
{
  Blynk.run();
  timer.run();
}