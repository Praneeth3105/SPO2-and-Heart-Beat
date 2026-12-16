
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>

// ========================================
// WIFI CONFIGURATION
// ========================================

const char* SSID = "OnePlus Nord CE 2 Lite 5G";
const char* PASSWORD = "AKTM@2231";

// ========================================
// FIREBASE CONFIGURATION
// ========================================

const char* API_KEY =
  "AIzaSyABPizbe828u6eBujbtIlmQ1fegu8z8no4";

const char* DB_URL =
  "https://warable-health-monitoring-default-rtdb.europe-west1.firebasedatabase.app";

const char* AUTH_EMAIL =
  "addagarlatanuja@gmail.com";

const char* AUTH_PASSWORD =
  "AKTM@2231";

const char* EXPECTED_UID =
  "4uLcLmNPliSip1euzYcPnuvFUGv1";

String idToken = "";

unsigned long tokenTime = 0;

// ========================================
// PIN CONFIGURATION
// ========================================

#define SDA_PIN 21
#define SCL_PIN 22
#define TEMP_PIN 4

#define FINGER_THRESHOLD 10000
#define UPLOAD_INTERVAL 5000

// ========================================
// SENSOR OBJECTS
// ========================================

Adafruit_SSD1306 display(128, 64, &Wire, -1);

MAX30105 sensor;

OneWire oneWire(TEMP_PIN);

DallasTemperature temp(&oneWire);

// ========================================
// GLOBAL VARIABLES
// ========================================

uint32_t ir[100];
uint32_t red[100];

uint32_t rawIR = 0;
uint32_t rawRED = 0;

int idx = 0;

int32_t hr = 0;
int32_t sp = 0;

int8_t vh = 0;
int8_t vs = 0;

float tc = 0;

bool finger = false;
unsigned long contactStart = 0;
bool tv = false;
bool ready = false;

unsigned long lt = 0;
unsigned long ld = 0;
unsigned long ls = 0;
unsigned long lastSample = 0;

// ========================================
// READING STRUCTURE
// ========================================

struct Reading {

  int32_t hr;
  int32_t sp;

  float tc;

  bool hv;
  bool sv;
  bool tv;
  bool contact;
};

QueueHandle_t queue;

// ========================================
// FIREBASE AUTHENTICATION
// ========================================

bool firebaseLogin() {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("WiFi not connected");

    return false;
  }

  Serial.println();
  Serial.println("Authenticating Firebase...");

  WiFiClientSecure client;

  // Academic prototype only.
  // Use trusted CA verification for real data.
  client.setInsecure();

  HTTPClient http;

  String url =
    "https://identitytoolkit.googleapis.com/v1/"
    "accounts:signInWithPassword?key=";

  url += API_KEY;

  http.setConnectTimeout(15000);
  http.setTimeout(15000);

  http.useHTTP10(true);

  if (!http.begin(client, url)) {

    Serial.println("Authentication connection failed");

    return false;
  }

  // Request uncompressed JSON

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  http.addHeader(
    "Accept",
    "application/json"
  );

  http.addHeader(
    "Accept-Encoding",
    "identity"
  );

  // Collect response headers

  const char* headerKeys[] = {

    "Content-Type",
    "Content-Encoding",
    "Content-Length",
    "Location"
  };

  http.collectHeaders(headerKeys, 4);

  // Prepare login request

  JsonDocument doc;

  doc["email"] = AUTH_EMAIL;
  doc["password"] = AUTH_PASSWORD;
  doc["returnSecureToken"] = true;

  String payload;

  serializeJson(doc, payload);

  // Send login request

  int code = http.POST(payload);

  String contentType =
    http.header("Content-Type");

  String contentEncoding =
    http.header("Content-Encoding");

  String contentLength =
    http.header("Content-Length");

  String response = http.getString();

  http.end();

  // ======================================
  // RESPONSE DIAGNOSTICS
  // ======================================

  Serial.print("Authentication HTTP Code: ");
  Serial.println(code);

  Serial.print("Content-Type: ");
  Serial.println(contentType);

  Serial.print("Content-Encoding: ");
  Serial.println(contentEncoding);

  Serial.print("Expected Content Length: ");
  Serial.println(contentLength);

  Serial.print("Response Length: ");
  Serial.println(response.length());

  response.trim();

  // Check empty response

  if (response.length() == 0) {

    Serial.println("ERROR: Empty server response");

    return false;
  }

  // Check response format

  if (response.startsWith("<")) {

    Serial.println(
      "ERROR: HTML received instead of JSON"
    );

    Serial.println(
      "Possible WiFi login page or network restriction"
    );

    Serial.println(
      "Try a personal mobile hotspot"
    );

    return false;
  }

  if (response.startsWith("{")) {

    Serial.println("JSON object received");

  } else {

    Serial.println("Unknown response format");

    Serial.print("First 8 bytes HEX: ");

    for (int i = 0;
         i < 8 && i < response.length();
         i++) {

      Serial.printf(
        "%02X ",
        (unsigned char)response[i]
      );
    }

    Serial.println();
  }

  // Check HTTP status

  if (code != 200) {

    Serial.println("Firebase Authentication Failed");

    JsonDocument errorDoc;

    DeserializationError err =
      deserializeJson(errorDoc, response);

    if (!err) {

      const char* message =
        errorDoc["error"]["message"] |
        "Unknown authentication error";

      Serial.print("Firebase Error: ");
      Serial.println(message);
    }

    return false;
  }

  // ======================================
  // PARSE FIREBASE JSON
  // ======================================

  JsonDocument result;

  DeserializationError error =
    deserializeJson(result, response);

  if (error) {

    Serial.print("Firebase JSON Error: ");
    Serial.println(error.c_str());

    Serial.print("Free Heap: ");
    Serial.println(ESP.getFreeHeap());

    return false;
  }

  // Display field names only
  // Never print authentication tokens

  Serial.println("Firebase response fields:");

  for (JsonPair item : result.as<JsonObject>()) {

    Serial.println(item.key().c_str());
  }

  // Verify required fields

  const char* token =
    result["idToken"].as<const char*>();

  const char* uid =
    result["localId"].as<const char*>();

  if (token == nullptr || token[0] == '\0') {

    Serial.println("ERROR: Firebase ID token missing");

    return false;
  }

  if (uid == nullptr || uid[0] == '\0') {

    Serial.println("ERROR: Firebase UID missing");

    return false;
  }

  Serial.print("Authenticated UID: ");
  Serial.println(uid);

  // Verify expected Firebase UID

  if (String(uid) != EXPECTED_UID) {

    Serial.println("ERROR: Firebase UID mismatch");

    Serial.println(
      "Check Firebase Authentication user"
    );

    return false;
  }

  idToken = String(token);

  tokenTime = millis();

  Serial.println("Firebase authenticated!");

  Serial.print("Token Length: ");
  Serial.println(idToken.length());

  return true;
}

// ========================================
// SEND DATA TO FIREBASE
// ========================================

bool sendToFirebase(Reading r) {

  if (WiFi.status() != WL_CONNECTED) {

    return false;
  }

  // Renew authentication when required

  if (idToken.length() == 0 ||
      millis() - tokenTime >= 3300000UL) {

    if (!firebaseLogin()) {

      return false;
    }
  }

  WiFiClientSecure client;

  // Academic prototype only
  client.setInsecure();

  HTTPClient http;

  String url =
    String(DB_URL) +
    "/health_monitor/readings.json?auth=" +
    idToken;

  JsonDocument doc;

  // Heart rate

  if (r.hv) {

    doc["heart_rate"] = r.hr;

  } else {

    doc["heart_rate"] = nullptr;
  }

  // Oxygen saturation

  if (r.sv) {

    doc["spo2"] = r.sp;

  } else {

    doc["spo2"] = nullptr;
  }

  // Temperature

  if (r.tv) {

    doc["temperature"] = r.tc;

  } else {

    doc["temperature"] = nullptr;
  }

  // Sensor validity

  doc["heart_valid"] = r.hv;
  doc["spo2_valid"] = r.sv;
  doc["temp_valid"] = r.tv;
  doc["finger_present"] = r.contact;

  // Firebase server timestamp

  doc["timestamp"][".sv"] = "timestamp";

  String payload;

  serializeJson(doc, payload);

  http.setConnectTimeout(15000);
  http.setTimeout(15000);

  http.useHTTP10(true);

  if (!http.begin(client, url)) {

    Serial.println("Firebase connection failed");

    return false;
  }

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  http.addHeader(
    "Accept-Encoding",
    "identity"
  );

  int code = http.POST(payload);

  String response = http.getString();

  http.end();

  Serial.print("Firebase HTTP: ");
  Serial.println(code);

  if (code == 200) {

    JsonDocument result;

    if (!deserializeJson(result, response)) {

      const char* readingId =
        result["name"].as<const char*>();

      if (readingId != nullptr &&
          readingId[0] != '\0') {

        Serial.println("Data stored in Firebase!");

        Serial.print("Reading ID: ");
        Serial.println(readingId);

        return true;
      }
    }

    Serial.println(
      "HTTP 200 but Firebase write not confirmed"
    );

    return false;
  }

  Serial.println("Firebase Upload Failed");

  if (code == 401) {

    idToken = "";

    Serial.println("Firebase token reset");
  }

  if (code == 403) {

    Serial.println("Check Firebase database rules");
  }

  return false;
}

// ========================================
// BACKGROUND NETWORK TASK
// ========================================

void network(void*) {

  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);

  WiFi.begin(SSID, PASSWORD);

  Serial.println("Connecting to WiFi...");

  Reading r;

  bool wasConnected = false;

  unsigned long lastWifiMessage = 0;

  for (;;) {

    if (WiFi.status() == WL_CONNECTED) {

      if (!wasConnected) {

        Serial.println();
        Serial.println("WiFi Connected!");

        Serial.print("ESP32 IP Address: ");
        Serial.println(WiFi.localIP());

        Serial.print("WiFi Signal: ");
        Serial.println(WiFi.RSSI());

        wasConnected = true;
      }

      if (xQueueReceive(
            queue,
            &r,
            pdMS_TO_TICKS(1000)
          ) == pdTRUE) {

        if (!sendToFirebase(r)) {

          // Avoid continuous authentication attempts

          vTaskDelay(pdMS_TO_TICKS(10000));
        }
      }

    } else {

      wasConnected = false;

      if (millis() - lastWifiMessage >= 5000) {

        lastWifiMessage = millis();

        Serial.print("Waiting for WiFi. Status: ");

        Serial.println(WiFi.status());
      }

      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
}

// ========================================
// OLED STARTUP DISPLAY
// ========================================

void startupDisplay() {

  display.clearDisplay();

  display.setTextSize(1);

  display.setTextColor(SSD1306_WHITE);

  display.setCursor(16, 5);
  display.println("SMART HEALTH");

  display.setCursor(10, 20);
  display.println("MONITORING SYSTEM");

  display.drawLine(
    0, 35, 127, 35, SSD1306_WHITE
  );

  display.setCursor(15, 45);
  display.println("Initializing...");

  display.display();
}

// ========================================
// SETUP
// ========================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();

  Serial.println("============================");
  Serial.println("SMART HEALTH MONITOR");
  Serial.println("FIREBASE DIAGNOSTIC VERSION");
  Serial.println("============================");

  Wire.begin(SDA_PIN, SCL_PIN);

  // ======================================
  // INITIALIZE OLED
  // ======================================

  if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        0x3C
      )) {

    Serial.println("OLED Initialization Error");

    while (1) {

      delay(100);
    }
  }

  Serial.println("OLED Ready");

  startupDisplay();

  // ======================================
  // INITIALIZE DS18B20
  // ======================================

  temp.begin();

  temp.setResolution(12);

  temp.setWaitForConversion(false);

  temp.requestTemperatures();

  lt = millis();

  Serial.print("DS18B20 Sensors Detected: ");

  Serial.println(temp.getDeviceCount());

  if (temp.getDeviceCount() > 0) {

    Serial.println("DS18B20 Ready");

  } else {

    Serial.println("DS18B20 Not Detected");
  }

  // ======================================
  // INITIALIZE MAX30102
  // ======================================

  ready = sensor.begin(
    Wire,
    I2C_SPEED_FAST
  );

  if (ready) {

    sensor.setup(
      60,     // LED brightness
      4,      // Sample averaging
      2,      // Red and IR mode
      100,    // Sample rate
      411,    // Pulse width
      4096    // ADC range
    );

    sensor.clearFIFO();

    Serial.println("MAX30102 Ready");

  } else {

    Serial.println("MAX30102 Not Detected");
  }

  // ======================================
  // CREATE NETWORK TASK
  // ======================================

  queue = xQueueCreate(
    1,
    sizeof(Reading)
  );

  if (queue) {

    BaseType_t taskResult = xTaskCreate(
      network,
      "network",
      16384,
      NULL,
      1,
      NULL
    );

    if (taskResult != pdPASS) {

      Serial.println("Network task creation failed");
    }

  } else {

    Serial.println("Network queue creation failed");
  }
}

// ========================================
// MAIN LOOP
// ========================================

void loop() {

  // ======================================
  // DS18B20 TEMPERATURE
  // ======================================

  if (millis() - lt >= 1000) {

    lt = millis();

    tc = temp.getTempCByIndex(0);

    tv = isfinite(tc) &&
         tc != DEVICE_DISCONNECTED_C &&
         tc >= -55 &&
         tc <= 125;

    temp.requestTemperatures();
  }

  // ======================================
  // MAX30102 HEART RATE AND SPO2
  // ======================================

  if (ready) {

    sensor.check();

    while (sensor.available()) {

      uint32_t r = sensor.getFIFORed();

      uint32_t i = sensor.getFIFOIR();

      sensor.nextSample();

      rawIR = i;
      rawRED = r;

      lastSample = millis();

      // Finger detection

      if (i < FINGER_THRESHOLD) {

        finger = false;

        idx = 0;

        vh = 0;
        vs = 0;

        hr = 0;
        sp = 0;

      } else {

        if (!finger) contactStart = millis();
        finger = true;

        red[idx] = r;
        ir[idx] = i;

        idx++;

        // Calculate HR and SpO2

        if (idx == 100) {

          maxim_heart_rate_and_oxygen_saturation(
            ir,
            100,
            red,
            &sp,
            &vs,
            &hr,
            &vh
          );

          // Preserve 75 samples

          for (int j = 0; j < 75; j++) {

            ir[j] = ir[j + 25];

            red[j] = red[j + 25];
          }

          idx = 75;
        }
      }
    }
  }

  // ======================================
  // CLEAR STALE SENSOR READINGS
  // ======================================

  if (millis() - lastSample > 2000) {

    finger = false;

    idx = 0;

    vh = 0;
    vs = 0;

    hr = 0;
    sp = 0;

    rawIR = 0;
    rawRED = 0;
  }

  // ======================================
  // VALIDATE READINGS
  // ======================================

  Reading r = {

    hr,

    sp,

    tc,

    finger && vh &&
    hr > 0 && hr <= 250,

    finger && vs &&
    sp > 0 && sp <= 100,

    tv && finger && millis() - contactStart >= 15000,
    finger
  };

  // ======================================
  // OLED DISPLAY
  // ======================================

  if (millis() - ld >= 1000) {

    ld = millis();

    display.clearDisplay();

    display.setTextSize(1);

    display.setTextColor(SSD1306_WHITE);

    display.setCursor(16, 0);

    display.println("HEALTH MONITOR");

    display.drawLine(
      0, 11, 127, 11, SSD1306_WHITE
    );

    // Heart rate

    display.setCursor(0, 17);

    display.print("Heart: ");

    if (r.hv) {

      display.print(hr);

    } else {

      display.print("--");
    }

    display.print(" BPM");

    // Oxygen saturation

    display.setCursor(0, 29);

    display.print("SpO2 : ");

    if (r.sv) {

      display.print(sp);

    } else {

      display.print("--");
    }

    display.print(" %");

    // Temperature

    display.setCursor(0, 41);

    display.print("Temp : ");

    if (r.tv) {

      display.print(tc, 1);

      display.print(" C");

    } else {

      display.print("--");
    }

    // Status message

    display.setCursor(0, 56);

    if (!ready) {

      display.print("MAX30102 Error");

    } else if (!finger) {

      display.print("Place your finger");

    } else if (!r.hv || !r.sv) {

      display.print("Measuring...");

    } else if (WiFi.status() == WL_CONNECTED) {

      display.print("WiFi Connected");

    } else {

      display.print("WiFi Offline");
    }

    display.display();

    // ====================================
    // SERIAL MONITOR
    // ====================================

    Serial.printf(
      "HR:%ld | SpO2:%ld | Temp:%.2f | "
      "IR:%lu | RED:%lu | Valid:%d%d%d\n",

      (long)hr,
      (long)sp,
      tc,

      (unsigned long)rawIR,
      (unsigned long)rawRED,

      r.hv,
      r.sv,
      r.tv
    );
  }

  // ======================================
  // UPLOAD EVERY 5 SECONDS
  // ======================================

  if (millis() - ls >= UPLOAD_INTERVAL) {

    ls = millis();

    if (queue) {

      xQueueOverwrite(queue, &r);
    }
  }

  delay(2);
}
