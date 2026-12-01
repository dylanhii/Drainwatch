/**
 * ============================================================================
 *  IoT-Based Drainage Monitoring with Automated Alerts and Forecasting
 *  Project: Majlis Daerah Limbang (MDL) - Final Year Project (Dylan Hii, UTS)
 *  Module : Main Hub (Gateway) — ESP32-S3
 * ============================================================================
 *  Role:
 *   1. Receives telemetry packets from Sensor Node A & Node B via ESP-NOW.
 *   2. Monitors own Solar + Rechargeable Battery power status.
 *   3. Connects to Wi-Fi Router (Internet Access).
 *   4. Forwards aggregated JSON data to Backend / Cloud Server via HTTP POST.
 * ============================================================================
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_now.h>
#include <HTTPClient.h>

// ------------------------- WIFI, TELEGRAM & BACKEND CONFIG ------------------
const char* WIFI_SSID       = "UTS-Student";
const char* WIFI_PASSWORD   = "student1234";
const char* BACKEND_URL     = "http://192.168.1.100:3000/api/telemetry";

#define BOT_TOKEN           "9134406278:AAHvIxnEpzrXejWLxg3GIutZDlXATGVi8Dw"
#define CHAT_ID             ""  // Paste your Telegram Chat ID or auto-detect in Firmware page
#define WARN_THRESHOLD_CM   75.0f
#define DANGER_THRESHOLD_CM 110.0f

// ESP32-S3 Hub Power Monitoring Pins
#define PIN_HUB_BATT_ADC    8
#define PIN_HUB_SOLAR_ADC   9
#define PIN_STATUS_LED      2

// ------------------------- ESP-NOW PACKET -----------------------------------
typedef struct __attribute__((packed)) {
  uint8_t  nodeId;          // 1 = Node A, 2 = Node B
  float    waterLevelCm;    // Measured water level (cm)
  float    rainIntensity;   // 0.0 - 100.0 %
  bool     isRaining;       // Rain condition
  float    batteryPct;      // Battery %
  bool     solarCharging;   // Solar charging active
  uint32_t uptimeSec;       // Uptime (s)
  uint32_t packetSeq;       // Sequence number
} DrainagePacket;

// Thread-safe queue flags for received packets
volatile bool hasNewNodeA = false;
volatile bool hasNewNodeB = false;
DrainagePacket pktNodeA;
DrainagePacket pktNodeB;

// ------------------------- ESP-NOW RECEIVE CALLBACK -------------------------
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
void onDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
#else
void onDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len) {
#endif
  if (len != sizeof(DrainagePacket)) {
    Serial.printf("[HUB] Ignored invalid packet size: %d bytes\n", len);
    return;
  }

  DrainagePacket incoming;
  memcpy(&incoming, incomingData, sizeof(DrainagePacket));

  if (incoming.nodeId == 1) {
    memcpy(&pktNodeA, &incoming, sizeof(DrainagePacket));
    hasNewNodeA = true;
  } else if (incoming.nodeId == 2) {
    memcpy(&pktNodeB, &incoming, sizeof(DrainagePacket));
    hasNewNodeB = true;
  }
}

// ------------------------- HELPERS ------------------------------------------
float readHubBatteryPct() {
  int raw = analogRead(PIN_HUB_BATT_ADC);
  float vBatt = (raw / 4095.0f) * 3.3f * 2.0f;
  return constrain(((vBatt - 3.0f) / 1.2f) * 100.0f, 0.0f, 100.0f);
}

bool isHubSolarCharging() {
  int raw = analogRead(PIN_HUB_SOLAR_ADC);
  float vSolar = (raw / 4095.0f) * 3.3f * 2.5f;
  return vSolar > 4.5f;
}

void ensureWiFiConnected() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("[HUB] Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[HUB] Wi-Fi Connected! IP: %s | Channel: %d\n",
                  WiFi.localIP().toString().c_str(),
                  WiFi.channel());
  } else {
    Serial.println("\n[HUB] Wi-Fi connection timed out. Will retry.");
  }
}

void forwardToBackend(const DrainagePacket &pkt) {
  ensureWiFiConnected();
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  http.begin(BACKEND_URL);
  http.addHeader("Content-Type", "application/json");

  String nodeName = (pkt.nodeId == 1) ? "NODE_A" : "NODE_B";
  String payload = "{";
  payload += "\"nodeId\":\"" + nodeName + "\",";
  payload += "\"waterLevelCm\":" + String(pkt.waterLevelCm, 2) + ",";
  payload += "\"rainIntensity\":" + String(pkt.rainIntensity, 1) + ",";
  payload += "\"isRaining\":" + String(pkt.isRaining ? "true" : "false") + ",";
  payload += "\"batteryPct\":" + String(pkt.batteryPct, 1) + ",";
  payload += "\"solarCharging\":" + String(pkt.solarCharging ? "true" : "false") + ",";
  payload += "\"hubBatteryPct\":" + String(readHubBatteryPct(), 1) + ",";
  payload += "\"hubSolarCharging\":" + String(isHubSolarCharging() ? "true" : "false") + ",";
  payload += "\"packetSeq\":" + String(pkt.packetSeq);
  payload += "}";

  int httpCode = http.POST(payload);
  if (httpCode > 0) {
    Serial.printf("[HUB] Forwarded %s -> Backend HTTP %d\n", nodeName.c_str(), httpCode);
    digitalWrite(PIN_STATUS_LED, HIGH);
  } else {
    Serial.printf("[HUB] HTTP POST failed: %s\n", http.errorToString(httpCode).c_str());
    digitalWrite(PIN_STATUS_LED, LOW);
  }
  http.end();

  // Direct ESP32-S3 Telegram Early Warning Notification
  if (strlen(CHAT_ID) > 0 && pkt.waterLevelCm >= WARN_THRESHOLD_CM) {
    String sev = (pkt.waterLevelCm >= DANGER_THRESHOLD_CM) ? "DANGER" : "WARNING";
    sendTelegramAlert("[" + sev + "] " + nodeName + " water level: " + String(pkt.waterLevelCm, 1) + " cm");
  }
}

void sendTelegramAlert(const String &msg) {
  if (WiFi.status() != WL_CONNECTED || strlen(CHAT_ID) == 0) return;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/sendMessage";
  if (https.begin(client, url)) {
    https.addHeader("Content-Type", "application/json");
    String body = "{\"chat_id\":\"" + String(CHAT_ID) + "\",\"text\":\"" + msg + "\"}";
    https.POST(body);
    https.end();
  }
}

// ------------------------- SETUP & LOOP -------------------------------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Initializing Main Hub (ESP32-S3 Gateway) ===");

  pinMode(PIN_STATUS_LED, OUTPUT);
  analogReadResolution(12);

  // Use WIFI_AP_STA so ESP-NOW and Wi-Fi Router STA coexist reliably
  WiFi.mode(WIFI_AP_STA);
  ensureWiFiConnected();

  Serial.print("[HUB] Main Hub STA MAC (copy to Node A & Node B): ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW initialization failed!");
    return;
  }

  esp_now_register_recv_cb(onDataRecv);
  Serial.println("[HUB] Ready. Listening for ESP-NOW packets from Node A & Node B...");
}

void loop() {
  if (hasNewNodeA) {
    hasNewNodeA = false;
    DrainagePacket copyA;
    memcpy(&copyA, (const void *)&pktNodeA, sizeof(DrainagePacket));
    Serial.printf("[HUB] Rx NODE_A | Water: %.1f cm | Rain: %.1f%%\n",
                  copyA.waterLevelCm, copyA.rainIntensity);
    forwardToBackend(copyA);
  }

  if (hasNewNodeB) {
    hasNewNodeB = false;
    DrainagePacket copyB;
    memcpy(&copyB, (const void *)&pktNodeB, sizeof(DrainagePacket));
    Serial.printf("[HUB] Rx NODE_B | Water: %.1f cm | Rain: %.1f%%\n",
                  copyB.waterLevelCm, copyB.rainIntensity);
    forwardToBackend(copyB);
  }

  delay(20);
}
