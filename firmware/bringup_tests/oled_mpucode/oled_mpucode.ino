#include <Wire.h>

#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

#include <MPU6050_light.h>

// ---------------- OLED ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_SDA 21
#define OLED_SCL 22
#define OLED_ADDRESS 0x3C
#define OLED_RESET -1

Adafruit_SH1106G display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// ---------------- MPU6050 ----------------
MPU6050 mpu(Wire);

void setup()
{
  Serial.begin(115200);

  // Start I2C
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(100000);  // keep at 100kHz, this chip was flaky above it

  // Start OLED
  if (!display.begin(OLED_ADDRESS, true))
  {
    Serial.println("OLED NOT FOUND");

    while (1) { delay(1000); }
  }

  Serial.println("OLED FOUND");

  // Start MPU6050 (MPU6050_light returns a status code, not bool: 0 = success)
  byte status = mpu.begin();

  if (status != 0)
  {
    Serial.print("MPU6050 NOT FOUND, status: ");
    Serial.println(status);

    display.clearDisplay();
    display.setTextColor(SH110X_WHITE);
    display.setTextSize(1);

    display.setCursor(0, 0);
    display.println("MPU6050 NOT FOUND");

    display.display();

    while (1) { delay(1000); }
  }

  Serial.println("MPU6050 FOUND");

  // Calibrate gyro offsets — keep the board still during this
  Serial.println("Calibrating gyro, keep still...");
  mpu.calcOffsets();
  Serial.println("Calibration done.");

  // Initial OLED screen
  display.clearDisplay();

  display.setTextColor(SH110X_WHITE);
  display.setTextSize(2);

  display.setCursor(0, 0);
  display.println("MPU6050");

  display.setCursor(0, 30);
  display.println("Starting...");

  display.display();

  delay(2000);
}

void loop()
{
  mpu.update();

  // ---------------- Serial Monitor ----------------

  Serial.print("Accel X: ");
  Serial.print(mpu.getAccX());
  Serial.print(" g   ");

  Serial.print("Y: ");
  Serial.print(mpu.getAccY());
  Serial.print("   Z: ");
  Serial.println(mpu.getAccZ());

  Serial.print("Gyro X: ");
  Serial.print(mpu.getGyroX());
  Serial.print(" deg/s   ");

  Serial.print("Y: ");
  Serial.print(mpu.getGyroY());
  Serial.print("   Z: ");
  Serial.println(mpu.getGyroZ());

  Serial.print("Temperature: ");
  Serial.print(mpu.getTemp());
  Serial.println(" C");

  Serial.println("-----------------------------");

  // ---------------- OLED ----------------

  display.clearDisplay();

  display.setTextColor(SH110X_WHITE);

  // Accelerometer
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.println("ACCELERATION (g)");

  display.setCursor(0, 12);
  display.print("X: ");
  display.print(mpu.getAccX(), 2);

  display.setCursor(65, 12);
  display.print("Y: ");
  display.print(mpu.getAccY(), 2);

  display.setCursor(0, 23);
  display.print("Z: ");
  display.print(mpu.getAccZ(), 2);

  // Gyroscope
  display.setCursor(0, 38);
  display.println("GYROSCOPE (deg/s)");

  display.setCursor(0, 50);
  display.print("X:");
  display.print(mpu.getGyroX(), 1);

  display.setCursor(43, 50);
  display.print("Y:");
  display.print(mpu.getGyroY(), 1);

  display.setCursor(86, 50);
  display.print("Z:");
  display.print(mpu.getGyroZ(), 1);

  display.display();

  delay(500);
}
