#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <DHT.h>

// ---------- DHT22 ----------
#define DHT_PIN 4
#define DHT_TYPE DHT22

DHT dht(DHT_PIN, DHT_TYPE);

// ---------- OLED ----------
#define OLED_SDA 21
#define OLED_SCL 22
#define OLED_ADDRESS 0x3C
#define OLED_RESET -1

Adafruit_SH1106G display(
  128,
  64,
  &Wire,
  OLED_RESET
);

void setup()
{
  Serial.begin(115200);

  // Start DHT22
  dht.begin();

  // Start I2C
  Wire.begin(OLED_SDA, OLED_SCL);

  // Start OLED
  if (!display.begin(OLED_ADDRESS, true))
  {
    Serial.println("OLED NOT FOUND");

    while (1);
  }

  Serial.println("OLED FOUND");

  // Initial screen
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(2);

  display.setCursor(0, 0);
  display.println("DHT22");

  display.setCursor(0, 30);
  display.println("Starting...");

  display.display();

  delay(2000);
}

void loop()
{
  // Read sensor
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  // Check for failed reading
  if (isnan(temperature) || isnan(humidity))
  {
    Serial.println("DHT22 ERROR");

    display.clearDisplay();

    display.setTextSize(2);
    display.setCursor(0, 0);
    display.println("DHT22");

    display.setCursor(0, 30);
    display.println("ERROR");

    display.display();

    delay(2000);
    return;
  }

  // Serial Monitor
  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  // OLED
  display.clearDisplay();

  display.setTextColor(SH110X_WHITE);

  // Temperature
  display.setTextSize(2);
  display.setCursor(0, 5);

  display.print("T: ");
  display.print(temperature, 1);
  display.println(" C");

  // Humidity
  display.setCursor(0, 35);

  display.print("H: ");
  display.print(humidity, 1);
  display.println("%");

  display.display();

  delay(2000);
}