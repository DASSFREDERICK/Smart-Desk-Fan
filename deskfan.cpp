#define BLYNK_TEMPLATE_ID   "TMPL6vW8Kz54A"
#define BLYNK_TEMPLATE_NAME "Smart Desk Fan Final"
#define BLYNK_AUTH_TOKEN    "RzAh3GY5JkWmIjIH7KYb3A4eseL5GHHx"

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>

// --- Network Credentials ---
#define WIFI_SSID "ga"
#define WIFI_PASS "12345678"

// --- Hardware Pin Definitions ---
#define DHTPIN      4
#define DHTTYPE     DHT22
DHT dht(DHTPIN, DHTTYPE);

// 4-Channel AC Fan Relays (Active-Low Module)
#define RELAY_OFF   13  // Pin 13 (Relay 1) - Left port (NO) left EMPTY as a safety gap
#define RELAY_SPD1  25  // Pin 25 (Relay 2) - Blue motor wire (Speed 1)
#define RELAY_SPD2  26  // Pin 26 (Relay 3) - White motor wire (Speed 2)
#define RELAY_SPD3  27  // Pin 27 (Relay 4) - Red motor wire (Speed 3)

HardwareSerial vc02(2); // RX2=GPIO 16, TX2=GPIO 17
BlynkTimer timer;
int currentSpeed = 0;

void setup() {
  Serial.begin(115200);
  vc02.begin(115200, SERIAL_8N1, 16, 17);

  pinMode(DHTPIN, INPUT_PULLUP); // Internal software pull-up active (Fixes sensor crash!)
  dht.begin();

  pinMode(RELAY_OFF,  OUTPUT);
  pinMode(RELAY_SPD1, OUTPUT);
  pinMode(RELAY_SPD2, OUTPUT);
  pinMode(RELAY_SPD3, OUTPUT);

  allRelaysOff(); // Isolate all coils on startup

  Serial.println("[System Boot] Connecting to Blynk Cloud via Wi-Fi...");
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASS);
  Serial.println("[System Boot] Operational Framework Successfully Linked!");

  // Non-blocking timer to broadcast environment data every 3 seconds
  timer.setInterval(3000L, sendSensorData);
  Serial.println("System Ready!");
}

// Global safety function to open all gates (Active-Low means HIGH is disconnected)
void allRelaysOff() {
  digitalWrite(RELAY_OFF,  HIGH);
  digitalWrite(RELAY_SPD1, HIGH);
  digitalWrite(RELAY_SPD2, HIGH);
  digitalWrite(RELAY_SPD3, HIGH);
}

void setSpeed(int speed) {
  // Interlocking Rule: Force break existing traces before making a new speed connection!
  allRelaysOff();
  delay(120); // Safe back-EMF suppression gap to protect internal winding coils

  currentSpeed = speed;

  switch (speed) {
    case 0: // FAN ABSOLUTE OFF
      // All relay gates remain open. No AC current passes to any speed winding.
      Serial.println("[Hardware Event] Fan Operation: ABSOLUTE OFF");
      break;

    case 1: // LOW SPEED ENGAGEMENT
      digitalWrite(RELAY_SPD1, LOW); // Closes Relay 2 (Blue Wire)
      Serial.println("[Hardware Event] Fan Operation: SPEED 1 ACTIVATED");
      break;

    case 2: // MEDIUM SPEED ENGAGEMENT
      digitalWrite(RELAY_SPD2, LOW); // Closes Relay 3 (White Wire)
      Serial.println("[Hardware Event] Fan Operation: SPEED 2 ACTIVATED");
      break;

    case 3: // HIGH SPEED ENGAGEMENT
      digitalWrite(RELAY_SPD3, LOW); // Closes Relay 4 (Red Wire)
      Serial.println("[Hardware Event] Fan Operation: SPEED 3 ACTIVATED");
      break;
  }

  // Push updated status back to your Blynk phone dashboard slider widget
  Blynk.virtualWrite(V0, currentSpeed);
}

// Handles incoming speed adjustment data from Blynk Mobile Slider layout
BLYNK_WRITE(V0) {
  int appRequestedSpeed = param.asInt();
  Serial.print("[Blynk Cloud] Slider Input Received: ");
  Serial.println(appRequestedSpeed);
  setSpeed(appRequestedSpeed);
}

void sendSensorData() {
  float temp = dht.readTemperature();
  delay(50); // Small timing break for the shared communication bus
  float hum  = dht.readHumidity();

  // Guard Clause: Instantly filters loose lines or sensor timeouts safely
  if (isnan(temp) || isnan(hum) || temp > 80.0 || hum > 99.9 || temp == 0.0) {
    Serial.println("[DHT22 Sensor Warning] Skipping erratic data frame safely.");
    return;
  }

  Blynk.virtualWrite(V1, temp);
  Blynk.virtualWrite(V2, hum);

  Serial.print("[Sensor Telemetry] Core Temp: "); Serial.print(temp, 1); Serial.print(" °C | ");
  Serial.print("Humidity: "); Serial.print(hum, 1); Serial.println(" %");
}

void loop() {
  Blynk.run();
  timer.run();

  // Synchronous VC-02 Voice Processing via Hardware UART2
  if (vc02.available() >= 2) {
    byte headerCheck = vc02.peek(); // Inspect the first byte in buffer

    if (headerCheck == 0xAA) {
      vc02.read(); // Purge the verified 0xAA header byte
      byte b2 = vc02.read(); // Extract the execution opcode command byte

      Serial.print("[VC-02 Voice Control] Received Opcode Payload: 0x0");
      Serial.println(b2, HEX);

      switch (b2) {
        case 0x01: setSpeed(0); break; // Voice "Turn off" command
        case 0x02: setSpeed(1); break; // Voice "Speed one" command
        case 0x03: setSpeed(2); break; // Voice "Speed two" command
        case 0x04: setSpeed(3); break; // Voice "Speed three" command
      }
    } else {
      vc02.read(); // Flush out alignment anomaly noise bytes safely
    }
  }
}
