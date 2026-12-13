#include <WiFi.h>
#include <esp_now.h>
#include <esp_mac.h>

// MUST be identical on Node 1 and Node 2. Do not reorder fields.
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
} TelemetryPacket_t;

TelemetryPacket_t rxPacket;
volatile bool newPacket = false;
volatile uint32_t packetCount = 0;
volatile int lastLen = 0;

void printMac(const char *label) {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  Serial.printf("%s MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                label, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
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
  newPacket = true;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  WiFi.mode(WIFI_STA);
  printMac("Node 2");
  Serial.printf("sizeof(TelemetryPacket_t) = %u bytes\n", (unsigned)sizeof(TelemetryPacket_t));

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init FAILED");
    while (true) delay(1000);
  }
  esp_now_register_recv_cb(onReceive);
  Serial.println("Node 2 ready, waiting for packets...");
}

void loop() {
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
  }

  // Debug: every 5 seconds, report if frames arrived but had the wrong length
  static uint32_t lastDbg = 0;
  if (millis() - lastDbg >= 5000) {
    lastDbg = millis();
    Serial.printf("[debug] packets ok=%lu, last frame length=%d\n",
                  (unsigned long)packetCount, (int)lastLen);
  }
}