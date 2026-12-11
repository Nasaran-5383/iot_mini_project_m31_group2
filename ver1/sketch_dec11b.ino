#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

// --- Pin Definitions ---
#define DHTPIN 4          // DHT11 Data pin
#define DHTTYPE DHT11
#define DUST_LED_PIN 25   // GP2Y1010AU0F Pin 3 (LED control)
#define DUST_VO_PIN 34    // GP2Y1010AU0F Pin 5 (Analog output - ADC1)

// --- Sensor & LCD Objects ---
LiquidCrystal_I2C lcd(0x27, 16, 2); // Change to (0x27, 20, 4) if using a 20x4 LCD
DHT dht(DHTPIN, DHTTYPE);

// Custom degree (°) and micro (µ) characters for standard HD44780 LCDs
byte degreeSymbol[8] = {
  0b00110, 0b01001, 0b01001, 0b00110,
  0b00000, 0b00000, 0b00000, 0b00000
};

byte microSymbol[8] = {
  0b00000, 0b10010, 0b10010, 0b10010,
  0b11100, 0b10000, 0b10000, 0b00000
};

// GP2Y1010AU0F Datasheet Timing (in microseconds)
const int samplingTime = 280;
const int deltaTime = 40;
const int sleepTime = 9680;

// Set to 1.5 if using a 10k/20k voltage divider (3.3V / 5V scaling), or 1.0 if direct
const float dividerRatio = 1.5; 

void setup() {
  Serial.begin(115200);
  
  pinMode(DUST_LED_PIN, OUTPUT);
  digitalWrite(DUST_LED_PIN, HIGH); // Turn IR LED off initially (Active LOW)
  
  dht.begin();
  lcd.init();
  lcd.backlight();
  
  lcd.createChar(0, degreeSymbol);
  lcd.createChar(1, microSymbol);
  
  lcd.setCursor(0, 0);
  lcd.print("Warming Sensors");
  delay(2000);
  lcd.clear();
}

float readDustDensity() {
  // 1. Turn on IR LED (Active LOW)
  digitalWrite(DUST_LED_PIN, LOW);
  delayMicroseconds(samplingTime);

  // 2. Read analog voltage
  int rawADC = analogRead(DUST_VO_PIN);

  // 3. Complete pulse cycle and turn IR LED off
  delayMicroseconds(deltaTime);
  digitalWrite(DUST_LED_PIN, HIGH);
  delayMicroseconds(sleepTime);

  // 4. Convert 12-bit ESP32 ADC (0-4095) to actual sensor voltage
  float calcVoltage = rawADC * (3.3 / 4095.0) * dividerRatio;

  // 5. Linear equation from Sharp GP2Y1010AU0F datasheet (0.5V clean air offset, 0.17V per 0.1mg/m3)
  float dustDensity = (0.17 * calcVoltage - 0.1) * 1000.0; // Convert mg/m3 to µg/m3

  // Clamp negative noise values in very clean air to 0
  if (dustDensity < 0) {
    dustDensity = 0.0;
  }

  return dustDensity;
}

void loop() {
  // Take 10 dust samples and average them for a stable reading
  float dustSum = 0;
  for (int i = 0; i < 10; i++) {
    dustSum += readDustDensity();
    delay(20);
  }
  int dust = round(dustSum / 10.0);

  // Read DHT11 values
  int humidity = dht.readHumidity();
  int temp = dht.readTemperature();

  if (isnan(humidity) || isnan(temp)) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("DHT11 Error!");
    delay(2000);
    return;
  }

  // Row 0: "Temp: X°, Hum: Y%RH" (Fits 16x2 LCD cleanly)
  lcd.setCursor(0, 0);
  lcd.print("Temp:");
  lcd.print(temp);
  lcd.write(0); // °
  lcd.print(" Hum:");
  lcd.print(humidity);
  lcd.print("%RH ");

  // Row 1: "Dust: Zµg/m3"
  lcd.setCursor(0, 1);
  lcd.print("Dust: ");
  lcd.print(dust);
  lcd.write(1); // µ
  lcd.print("g/m3    ");

  // Wait 2 seconds before next DHT11 cycle
  delay(2000);
}