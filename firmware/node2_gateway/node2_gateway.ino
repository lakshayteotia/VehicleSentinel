#include <WiFi.h>
#include <esp_now.h>
#include <esp_mac.h>
#include "config.h"   // WIFI_SSID, WIFI_PASSWORD (not committed to git)

// ================= ESP-NOW PEER =================
// REPLACE with the Node 1 bytes that already work in your current sketch
uint8_t node1Mac[] = {0x8C, 0x94, 0xDF, 0x91, 0x3D, 0xA0};

// ================= PACKETS (must match Node 1 exactly) =================
typedef struct {
  float temperature;
  float humidity;
  float ax, ay, az;
  float gx, gy, gz;
  float latitude;
  float longitude;
  float speed_kmh;
  bool gps_valid;
  uint8_t event_flags;
  uint32_t timestamp;
} TelemetryPacket_t;     // 52 bytes

typedef struct {
  bool command_valid;
  float speed_limit;
  float geofence_lat;
  float geofence_lng;
  float geofence_radius;
  uint32_t timestamp;
} CommandPacket_t;       // 24 bytes

TelemetryPacket_t rxPacket;
volatile bool newPacket = false;
volatile uint32_t packetCount = 0;
volatile int lastLen = 0;
volatile uint32_t lastPacketMs = 0;
volatile uint32_t cmdOK = 0, cmdFail = 0;

// ================= WiFi state =================
bool wifiWasUp = false;
uint32_t lastWifiAttempt = 0;

void printMac(const char *label) {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  Serial.printf("%s MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                label, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

bool macIsZero(const uint8_t *m) {
  for (int i = 0; i < 6; i++) if (m[i]) return false;
  return true;
}

void printWifiInfo() {
  Serial.printf("WiFi connected. IP=%s  RSSI=%d dBm  CHANNEL=%d\n",
                WiFi.localIP().toString().c_str(), WiFi.RSSI(), WiFi.channel());
}

// ================= ESP-NOW callbacks =================
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 0)
void onSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
#else
void onSent(const uint8_t *mac, esp_now_send_status_t status) {
#endif
  if (status == ESP_NOW_SEND_SUCCESS) cmdOK++; else cmdFail++;
}

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
#else
void onReceive(const uint8_t *mac, const uint8_t *data, int len) {
#endif
  lastLen = len;
  if (len != sizeof(TelemetryPacket_t)) return;
  memcpy(&rxPacket, data, sizeof(rxPacket));
  packetCount++;
  lastPacketMs = millis();
  newPacket = true;
}

// ================= WiFi =================
void connectWiFi(uint32_t timeoutMs) {
  Serial.printf("Connecting to \"%s\"", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    printWifiInfo();
    wifiWasUp = true;
  } else {
    Serial.printf("WiFi connect FAILED (status %d). Will keep retrying.\n", WiFi.status());
  }
}

// Called every loop: reports changes, retries a dropped connection every 10 s
void maintainWiFi() {
  bool up = (WiFi.status() == WL_CONNECTED);
  if (up && !wifiWasUp)  { Serial.println("WiFi reconnected."); printWifiInfo(); }
  if (!up && wifiWasUp)  { Serial.println("WiFi connection LOST."); }
  wifiWasUp = up;

  if (!up && millis() - lastWifiAttempt >= 10000) {
    lastWifiAttempt = millis();
    Serial.println("WiFi down, retrying...");
    WiFi.reconnect();
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(500);

  if (macIsZero(node1Mac)) {
    Serial.println("ERROR: set node1Mac to your working Node 1 bytes");
    while (true) delay(1000);
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);          // modem sleep can make ESP-NOW miss frames
  WiFi.setAutoReconnect(true);
  printMac("Node 2");
  Serial.printf("sizeof(TelemetryPacket_t) = %u bytes\n", (unsigned)sizeof(TelemetryPacket_t));
  Serial.printf("sizeof(CommandPacket_t)   = %u bytes\n", (unsigned)sizeof(CommandPacket_t));

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init FAILED");
    while (true) delay(1000);
  }
  esp_now_register_recv_cb(onReceive);
  esp_now_register_send_cb(onSent);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, node1Mac, 6);
  peer.channel = 0;              // 0 = whatever channel the radio is on
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Failed to add Node 1 as peer");
    while (true) delay(1000);
  }

  connectWiFi(15000);
  Serial.println("Node 2 ready, waiting for packets...");
}

// ================= LOOP =================
void loop() {
  maintainWiFi();

  if (newPacket) {
    newPacket = false;
    Serial.printf("\n--- Packet #%lu received ---\n", (unsigned long)packetCount);
    Serial.printf("Temp: %.1f C  Hum: %.1f %%\n", rxPacket.temperature, rxPacket.humidity);
    Serial.printf("Accel: %.2f %.2f %.2f g\n", rxPacket.ax, rxPacket.ay, rxPacket.az);
    Serial.printf("Gyro:  %.2f %.2f %.2f dps\n", rxPacket.gx, rxPacket.gy, rxPacket.gz);
    Serial.printf("GPS valid: %d  Lat: %.6f  Lon: %.6f  Speed: %.1f\n",
                  rxPacket.gps_valid, rxPacket.latitude, rxPacket.longitude, rxPacket.speed_kmh);
    Serial.printf("Flags: 0x%02X  Timestamp: %lu ms\n",
                  rxPacket.event_flags, (unsigned long)rxPacket.timestamp);

    CommandPacket_t cmd = {true, 60.0f, 28.6139f, 77.2090f, 100.0f, (uint32_t)millis()};
    esp_err_t r = esp_now_send(node1Mac, (uint8_t *)&cmd, sizeof(cmd));
    Serial.printf("Command: %s | delivered OK=%lu FAIL=%lu\n",
                  r == ESP_OK ? "queued" : "NOT queued",
                  (unsigned long)cmdOK, (unsigned long)cmdFail);
  }

  // Every 5 s: link health, including how long telemetry has been silent
  static uint32_t lastDbg = 0;
  if (millis() - lastDbg >= 5000) {
    lastDbg = millis();
    uint32_t silent = (lastPacketMs == 0) ? 0 : (millis() - lastPacketMs) / 1000;
    Serial.printf("[debug] wifi=%s ch=%d packets=%lu last_len=%d silent=%lus\n",
                  WiFi.status() == WL_CONNECTED ? "up" : "DOWN", WiFi.channel(),
                  (unsigned long)packetCount, (int)lastLen, (unsigned long)silent);
    if (lastPacketMs != 0 && silent > 6) {
      Serial.println("[warn] no telemetry. If WiFi is up, Node 1's channel must equal Node 2's channel above.");
    }
  }
}