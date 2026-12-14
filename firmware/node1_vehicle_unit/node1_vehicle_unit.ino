#include <Wire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_mac.h>
#include <esp_wifi.h>


#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <MPU6050_light.h>
#include <DHT.h>
#include <TinyGPS++.h>

// ================= PINS =================
#define DHT_PIN      4
#define DHT_TYPE     DHT22
#define I2C_SDA      21
#define I2C_SCL      22
#define OLED_ADDRESS 0x3C
#define GPS_RX       16   // ESP32 RX <- GPS TX
#define GPS_TX       17   // ESP32 TX -> GPS RX
#define ESPNOW_CHANNEL 1   // must equal the ch= value in Node 2's [debug] line

// ================= ESP-NOW PEER =================
uint8_t node2Mac[] = {0x20, 0x50, 0x0D, 0xCE, 0xBC, 0x10};   // Node 2 (gateway)

// ================= OBJECTS =================
DHT dht(DHT_PIN, DHT_TYPE);
MPU6050 mpu(Wire);
Adafruit_SH1106G display(128, 64, &Wire, -1);
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

// ================= PACKETS (must match Node 2 exactly) =================
typedef struct {
  float temperature;
  float humidity;
  float ax, ay, az;      // g
  float gx, gy, gz;      // deg/s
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

TelemetryPacket_t telemetry = {};

// Settings that commands will update (used by event detection on Day 14)
float speedLimit = 60.0f;
float geoLat = 0.0f, geoLng = 0.0f, geoRadius = 0.0f;

// ================= COMMAND RECEIVE =================
CommandPacket_t cmdRx;
volatile bool newCmd = false;
volatile uint32_t cmdCount = 0;

// ================= TIMERS =================
uint32_t lastRead = 0, lastOLED = 0, lastScreenSwitch = 0;
uint8_t currentScreen = 0;
const uint32_t SENSOR_INTERVAL = 2000;
const uint32_t OLED_INTERVAL   = 250;
const uint32_t SCREEN_INTERVAL = 4000;

// ================= SEND STATS =================
volatile uint32_t sendOK = 0, sendFail = 0;

void printMac(const char *label) {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  Serial.printf("%s MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                label, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// Send callback (signature depends on core version)
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 0)
void onSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
#else
void onSent(const uint8_t *mac, esp_now_send_status_t status) {
#endif
  if (status == ESP_NOW_SEND_SUCCESS) sendOK++; else sendFail++;
}

// Receive callback: commands from Node 2
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
#else
void onReceive(const uint8_t *mac, const uint8_t *data, int len) {
#endif
  if (len != sizeof(CommandPacket_t)) return;
  memcpy(&cmdRx, data, sizeof(cmdRx));
  cmdCount++;
  newCmd = true;
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== VehicleSentinel NODE 1 ===");

  dht.begin();
  telemetry.temperature = NAN;
  telemetry.humidity = NAN;

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000);

  if (!display.begin(OLED_ADDRESS, true)) {
    Serial.println("ERROR: OLED not found");
    while (true) delay(1000);
  }
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("VehicleSentinel");
  display.println("Keep board STILL");
  display.println("Calibrating IMU...");
  display.display();

  byte status = mpu.begin();
  if (status != 0) {
    Serial.printf("ERROR: MPU6050 init failed (code %d)\n", status);
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("MPU6050 ERROR");
    display.display();
    while (true) delay(1000);
  }
  delay(1000);
  mpu.calcOffsets();
  Serial.println("MPU6050 calibrated");

  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);

  // ---- ESP-NOW ----
  WiFi.mode(WIFI_STA);

esp_wifi_set_promiscuous(true);
esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
esp_wifi_set_promiscuous(false);

uint8_t ch; wifi_second_chan_t sc;
esp_wifi_get_channel(&ch, &sc);
Serial.printf("Node 1 radio channel: %u\n", ch);


  printMac("Node 1");
  Serial.printf("sizeof(TelemetryPacket_t) = %u bytes\n", (unsigned)sizeof(TelemetryPacket_t));
  Serial.printf("sizeof(CommandPacket_t)   = %u bytes\n", (unsigned)sizeof(CommandPacket_t));

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init FAILED");
    while (true) delay(1000);
  }
  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceive);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, node2Mac, 6);
  peer.channel = 0;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Failed to add Node 2 as peer");
    while (true) delay(1000);
  }
  Serial.println("ESP-NOW ready. Node 1 running.");

  lastRead = lastOLED = lastScreenSwitch = millis();
}

// ================= READ SENSORS =================
void read_all_sensors(TelemetryPacket_t *pkt) {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) pkt->temperature = t;
  if (!isnan(h)) pkt->humidity = h;

  mpu.update();
  pkt->ax = mpu.getAccX();
  pkt->ay = mpu.getAccY();
  pkt->az = mpu.getAccZ();
  pkt->gx = mpu.getGyroX();
  pkt->gy = mpu.getGyroY();
  pkt->gz = mpu.getGyroZ();

  pkt->gps_valid = gps.location.isValid() && gps.location.age() < 5000;
  if (pkt->gps_valid) {
    pkt->latitude  = gps.location.lat();
    pkt->longitude = gps.location.lng();
    pkt->speed_kmh = (gps.speed.isValid() && gps.speed.age() < 5000) ? gps.speed.kmph() : 0.0f;
  } else {
    pkt->speed_kmh = 0.0f;
  }

  pkt->event_flags = 0;      // event detection comes on Day 14
  pkt->timestamp = millis();
}

// ================= OLED =================
void update_oled(TelemetryPacket_t *pkt) {
  uint32_t now = millis();
  if (now - lastScreenSwitch >= SCREEN_INTERVAL) {
    currentScreen = !currentScreen;
    lastScreenSwitch = now;
  }

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);

  if (currentScreen == 0) {
    display.setCursor(0, 0);  display.print("VEHICLESENTINEL");
    display.setCursor(0, 10);
    display.print("T:");
    if (!isnan(pkt->temperature)) display.print(pkt->temperature, 1); else display.print("--");
    display.print(" H:");
    if (!isnan(pkt->humidity)) display.print(pkt->humidity, 0); else display.print("--");
    display.print("%");
    display.setCursor(0, 20); display.printf("Ax:%.2f Ay:%.2f", pkt->ax, pkt->ay);
    display.setCursor(0, 30); display.printf("Az:%.2f g", pkt->az);
    display.setCursor(0, 40); display.printf("Gx:%.1f Gy:%.1f", pkt->gx, pkt->gy);
    display.setCursor(0, 48); display.printf("Gz:%.1f dps", pkt->gz);
    display.setCursor(0, 56);
    if (pkt->gps_valid) display.printf("GPS:FIX %.1fkm/h", pkt->speed_kmh);
    else display.print("GPS:SEARCHING");
  } else {
    display.setCursor(0, 0);  display.print("GPS TELEMETRY");
    display.setCursor(0, 12); display.print(pkt->gps_valid ? "Status: FIXED" : "Status: NO FIX");
    display.setCursor(0, 22); display.print("Lat:");
    if (pkt->gps_valid) display.print(pkt->latitude, 6); else display.print("--");
    display.setCursor(0, 32); display.print("Lon:");
    if (pkt->gps_valid) display.print(pkt->longitude, 6); else display.print("--");
    display.setCursor(0, 42);
    display.printf("TX:%lu/%lu CMD:%lu", (unsigned long)sendOK, (unsigned long)sendFail,
                   (unsigned long)cmdCount);
    display.setCursor(0, 52);
    display.printf("Sats:%d Lim:%.0f",
                   gps.satellites.isValid() ? (int)gps.satellites.value() : 0, speedLimit);
  }
  display.display();
}

// ================= SERIAL =================
void print_serial(TelemetryPacket_t *pkt, esp_err_t r) {
  Serial.printf("\n--- %lu ms ---\n", (unsigned long)pkt->timestamp);
  Serial.printf("T=%.1f C  H=%.1f %%\n", pkt->temperature, pkt->humidity);
  Serial.printf("Accel g: %.3f %.3f %.3f\n", pkt->ax, pkt->ay, pkt->az);
  Serial.printf("Gyro dps: %.2f %.2f %.2f\n", pkt->gx, pkt->gy, pkt->gz);
  if (pkt->gps_valid)
    Serial.printf("GPS FIX: %.6f, %.6f  %.1f km/h\n", pkt->latitude, pkt->longitude, pkt->speed_kmh);
  else
    Serial.printf("GPS NO FIX  sats=%d  chars=%lu\n",
                  gps.satellites.isValid() ? (int)gps.satellites.value() : 0,
                  (unsigned long)gps.charsProcessed());
  Serial.printf("ESP-NOW queued: %s | OK=%lu FAIL=%lu\n",
                r == ESP_OK ? "yes" : "NO",
                (unsigned long)sendOK, (unsigned long)sendFail);
}

// ================= LOOP =================
void loop() {
  // GPS must be fed on every pass, never inside a timer
  while (gpsSerial.available() > 0) gps.encode(gpsSerial.read());

  uint32_t now = millis();

  if (now - lastRead >= SENSOR_INTERVAL) {
    lastRead = now;
    read_all_sensors(&telemetry);
    esp_err_t r = esp_now_send(node2Mac, (uint8_t *)&telemetry, sizeof(telemetry));
    print_serial(&telemetry, r);
  }

  if (newCmd) {
    newCmd = false;
    if (cmdRx.command_valid) {
      speedLimit = cmdRx.speed_limit;
      geoLat     = cmdRx.geofence_lat;
      geoLng     = cmdRx.geofence_lng;
      geoRadius  = cmdRx.geofence_radius;
    }
    Serial.printf("CMD #%lu: limit=%.1f geo=(%.4f, %.4f) r=%.0f\n",
                  (unsigned long)cmdCount, speedLimit, geoLat, geoLng, geoRadius);
  }

  if (now - lastOLED >= OLED_INTERVAL) {
    lastOLED = now;
    update_oled(&telemetry);
  }
}