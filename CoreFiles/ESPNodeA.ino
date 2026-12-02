/**
 * ============================================================================
 *  IoT-Based Drainage Monitoring with Automated Alerts and Forecasting
 *  Project: Majlis Daerah Limbang (MDL) - Final Year Project (Dylan Hii, UTS)
 *  Module : Sensor Node A (Drainage Location A) — ESP32-S3
 * ============================================================================
 *  Hardware:
 *   - MCU              : ESP32-S3
 *   - Water Level      : Ultrasonic Sensor (HC-SR04 / JSN-SR04T waterproof)
 *   - Rainfall         : Raindrop Sensor Module (Analog + Digital)
 *   - Power Supply     : Solar Panel + LiFePO4/Li-Ion Rechargeable Battery
 *   - Communication    : ESP-NOW -> Main Hub (ESP32-S3) every 30 seconds
 * ============================================================================
 */

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

// ------------------------- CONFIGURATION ------------------------------------
#define NODE_ID             1           // 1 = Sensor Node A, 2 = Sensor Node B
#define NODE_NAME           "NODE_A"
#define LOCATION_NAME       "Drainage Location A"
#define SAMPLE_INTERVAL_MS  30000UL     // 30-second cycle (matches flowchart)

// Replace with your Main Hub ESP32-S3 Wi-Fi STA MAC Address
uint8_t MAIN_HUB_MAC[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};

// Optional: Set to the same Wi-Fi channel as the Main Hub's router
#define ESPNOW_WIFI_CHANNEL 1

// Sensor Calibration (Drainage depth in cm from sensor face to drain bed)
#define DRAIN_TOTAL_DEPTH_CM 150.0f

// ESP32-S3 Safe GPIO Pinout
#define PIN_TRIG            4
#define PIN_ECHO            5
#define PIN_RAIN_ANALOG     6           // ADC1_CH5
#define PIN_RAIN_DIGITAL    7
#define PIN_BATT_ADC        8           // ADC1_CH7 (via voltage divider)
#define PIN_SOLAR_ADC       9           // ADC1_CH8 (via voltage divider)
#define PIN_STATUS_LED      2

// ------------------------- ESP-NOW PACKET -----------------------------------
typedef struct __attribute__((packed)) {
  uint8_t  nodeId;          // 1 = Node A, 2 = Node B
  float    waterLevelCm;    // Measured water level from drain bed (cm)
  float    rainIntensity;   // 0.0 (Dry) to 100.0 (Heavy Rain %)
  bool     isRaining;       // Digital rain trigger
  float    batteryPct;      // Rechargeable battery state of charge (%)
  bool     solarCharging;   // True if solar panel is actively charging
  uint32_t uptimeSec;       // Node uptime in seconds
  uint32_t packetSeq;       // Sequence counter
} DrainagePacket;

DrainagePacket txPacket;
esp_now_peer_info_t peerInfo;
uint32_t seqCounter = 0;
unsigned long lastSampleMs = 0;

// ------------------------- CALLBACKS ----------------------------------------
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
#else
void onDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
#endif
  Serial.printf("[%s] ESP-NOW Delivery: %s\n",
                NODE_NAME,
                status == ESP_NOW_SEND_SUCCESS ? "SUCCESS" : "FAILED");
  digitalWrite(PIN_STATUS_LED, status == ESP_NOW_SEND_SUCCESS ? HIGH : LOW);
}

// ------------------------- SENSOR HELPERS -----------------------------------
float readWaterLevelCm() {
  // Take 5-sample median/average for noise rejection
  float sumCm = 0.0f;
  int validCount = 0;

  for (int i = 0; i < 5; i++) {
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_TRIG, LOW);

    long duration = pulseIn(PIN_ECHO, HIGH, 30000); // 30ms timeout (~5m)
    if (duration > 0) {
      float distanceToWater = (duration * 0.0343f) / 2.0f;
      float waterLevel = DRAIN_TOTAL_DEPTH_CM - distanceToWater;
      if (waterLevel < 0.0f) waterLevel = 0.0f;
      if (waterLevel > DRAIN_TOTAL_DEPTH_CM) waterLevel = DRAIN_TOTAL_DEPTH_CM;
      sumCm += waterLevel;
      validCount++;
    }
    delay(40);
  }

  return validCount > 0 ? (sumCm / validCount) : 0.0f;
}

float readRainIntensityPct() {
  int raw = analogRead(PIN_RAIN_ANALOG); // 12-bit ADC: 0 (wet) .. 4095 (dry)
  float pct = (1.0f - (raw / 4095.0f)) * 100.0f;
  return constrain(pct, 0.0f, 100.0f);
}

float readBatteryPct() {
  int raw = analogRead(PIN_BATT_ADC);
  // Assuming 1:2 voltage divider on a 3.0V - 4.2V Li-Ion cell
  float vBatt = (raw / 4095.0f) * 3.3f * 2.0f;
  float pct = ((vBatt - 3.0f) / (4.2f - 3.0f)) * 100.0f;
  return constrain(pct, 0.0f, 100.0f);
}

bool isSolarCharging() {
  int raw = analogRead(PIN_SOLAR_ADC);
  float vSolar = (raw / 4095.0f) * 3.3f * 2.5f;
  return vSolar > 4.5f;
}

// ------------------------- SETUP & LOOP -------------------------------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.printf("\n=== Initializing %s (%s) ===\n", NODE_NAME, LOCATION_NAME);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_RAIN_DIGITAL, INPUT_PULLUP);
  pinMode(PIN_STATUS_LED, OUTPUT);
  analogReadResolution(12);

  // Initialize Wi-Fi in Station mode for ESP-NOW
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(ESPNOW_WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

  Serial.print("Node MAC Address: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW initialization failed!");
    return;
  }

  esp_now_register_send_cb(onDataSent);

  memcpy(peerInfo.peer_addr, MAIN_HUB_MAC, 6);
  peerInfo.channel = ESPNOW_WIFI_CHANNEL;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERROR: Failed to add Main Hub peer!");
    return;
  }

  Serial.println("System Initialized. Starting 30-second monitoring loop.");
}

void loop() {
  unsigned long now = millis();
  if (lastSampleMs == 0 || (now - lastSampleMs >= SAMPLE_INTERVAL_MS)) {
    lastSampleMs = now;

    txPacket.nodeId        = NODE_ID;
    txPacket.waterLevelCm  = readWaterLevelCm();
    txPacket.rainIntensity = readRainIntensityPct();
    txPacket.isRaining     = (digitalRead(PIN_RAIN_DIGITAL) == LOW) || (txPacket.rainIntensity > 20.0f);
    txPacket.batteryPct    = readBatteryPct();
    txPacket.solarCharging = isSolarCharging();
    txPacket.uptimeSec     = now / 1000UL;
    txPacket.packetSeq     = ++seqCounter;

    Serial.printf("[%s] Seq #%lu | Water: %.1f cm | Rain: %.1f%% (%s) | Batt: %.0f%% | Solar: %s\n",
                  NODE_NAME,
                  (unsigned long)txPacket.packetSeq,
                  txPacket.waterLevelCm,
                  txPacket.rainIntensity,
                  txPacket.isRaining ? "RAINING" : "DRY",
                  txPacket.batteryPct,
                  txPacket.solarCharging ? "CHG" : "IDLE");

    esp_err_t result = esp_now_send(MAIN_HUB_MAC, (uint8_t *)&txPacket, sizeof(txPacket));
    if (result != ESP_OK) {
      Serial.printf("[%s] esp_now_send error: %d\n", NODE_NAME, result);
    }
  }
}
