#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// WiFi Configuration
const char* ssid = "Zazu";
const char* password = "12345678";

// Supabase Configuration
const String supabase_URL = "https://qvmvlrvltwuabwleqjkg.supabase.co";
const String supabaseKey = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6InF2bXZscnZsdHd1YWJ3bGVxamtnIiwicm9sZSI6ImFub24iLCJpYXQiOjE3MzkzNTAwNjAsImV4cCI6MjA1NDkyNjA2MH0.V3PQbBR_6fN2kMjsNKvbBvnMt_nBYd9tv2FvhMhpIsc";
String sensorDataEndpoint = supabase_URL + "/rest/v1/sensor_data";

// Hardware Configuration
const int sensorPins[] = {32, 33, 34};
const int LED_PIN = 2; // Built-in LED for status

// Sensor Calibration
const int NUM_SENSORS = 3;
float MIN_KG = 0.0;
float MAX_KG = 45.0;

int minRawValues[NUM_SENSORS]; // will be set automatically
int maxRawValues[NUM_SENSORS] = {3000, 3000, 3000}; // raw values at MAX_KG force

// Variables
float sensorValuesKg[NUM_SENSORS];
unsigned long lastSendTime = 0;
const unsigned long sendInterval = 30000;

void setup() {
  Serial.begin(115200);
  while (!Serial);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  connectToWiFi();

  for (int i = 0; i < NUM_SENSORS; i++) {
    pinMode(sensorPins[i], INPUT);
  }

  // Auto-zero calibration
  Serial.println("Calibrating zero-force (minRawValues)...");
  for (int i = 0; i < NUM_SENSORS; i++) {
    int sum = 0;
    for (int j = 0; j < 10; j++) {
      sum += analogRead(sensorPins[i]);
      delay(10);
    }
    minRawValues[i] = sum / 10;
  }

  Serial.println("\nCalibration Values:");
  for (int i = 0; i < NUM_SENSORS; i++) {
    Serial.print("Sensor ");
    Serial.print(i + 1);
    Serial.print(": MinRaw=");
    Serial.print(minRawValues[i]);
    Serial.print(", MaxRaw=");
    Serial.println(maxRawValues[i]);
  }

  testSupabaseConnection();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi();
    delay(1000);
    return;
  }

  readSensors();
  displaySensorData();

  if (millis() - lastSendTime >= sendInterval) {
    if (sendToSupabase()) {
      lastSendTime = millis();
      digitalWrite(LED_PIN, HIGH);
      delay(200);
      digitalWrite(LED_PIN, LOW);
    }
  }
  delay(30000);
}

void connectToWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nFailed to connect");
  }
}

void testSupabaseConnection() {
  HTTPClient http;
  http.begin(sensorDataEndpoint);
  http.addHeader("apikey", supabaseKey);

  int httpCode = http.GET();

  Serial.print("Supabase connection test: ");
  if (httpCode == 200) {
    Serial.println("OK");
  } else {
    Serial.print("FAILED (");
    Serial.print(httpCode);
    Serial.println(")");
    if (httpCode > 0) {
      Serial.println(http.getString());
    }
  }
  http.end();
}

void readSensors() {
  for (int i = 0; i < NUM_SENSORS; i++) {
    int rawValue = 0;
    for (int j = 0; j < 5; j++) {
      rawValue += analogRead(sensorPins[i]);
      delay(10);
    }
    rawValue /= 5;

    rawValue = constrain(rawValue, minRawValues[i], maxRawValues[i]);
    sensorValuesKg[i] = map(rawValue, minRawValues[i], maxRawValues[i], MIN_KG * 100, MAX_KG * 100) / 100.0;
    sensorValuesKg[i] = max(0.0f, sensorValuesKg[i]);
  }
}

void displaySensorData() {
  Serial.println("Current Readings:");
  for (int i = 0; i < NUM_SENSORS; i++) {
    Serial.print("Sensor ");
    Serial.print(i + 1);
    Serial.print(": ");
    Serial.print(sensorValuesKg[i], 2);
    Serial.print(" kg (Raw: ");
    Serial.print(analogRead(sensorPins[i]));
    Serial.println(")");
  }
  Serial.println("-------------------");
}

bool sendToSupabase() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("No WiFi connection");
    return false;
  }

  HTTPClient http;
  http.begin(sensorDataEndpoint);

  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", supabaseKey);
  http.addHeader("Authorization", "Bearer " + supabaseKey);
  http.addHeader("Prefer", "return=minimal");

  JsonDocument doc;
  doc["sensor1"] = sensorValuesKg[0];
  doc["sensor2"] = sensorValuesKg[1];
  doc["sensor3"] = sensorValuesKg[2];

  String payload;
  serializeJson(doc, payload);

  Serial.println("Sending: " + payload);
  int httpCode = http.POST(payload);

  if (httpCode > 0) {
    Serial.print("HTTP ");
    Serial.println(httpCode);
    String response = http.getString();
    Serial.println(response);

    if (httpCode == 200 || httpCode == 201) {
      Serial.println(">> Data successfully reached Supabase!");
      return true;
    }
  } else {
    Serial.print("Error: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
  return false;
}
