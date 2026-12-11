// --- Blynk Configuration (Must stay at the very top) ---
#define BLYNK_TEMPLATE_ID           "TMPL6r37wT9MM"
#define BLYNK_TEMPLATE_NAME         "Quickstart Template"
#define BLYNK_AUTH_TOKEN            "t8QIlvLqw0DDKqWJdA0NZ-z8erCsAdVc"
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

// --- WiFi Credentials ---
char ssid[] = "WNhome_2.4GHz";
char pass[] = "9386wnna";

// --- Pin Definitions ---
#define DHTPIN 4          // DHT11 Data pin
#define DHTTYPE DHT11
#define DUST_LED_PIN 25   // GP2Y1010AU0F Pin 3 (LED control)
#define DUST_VO_PIN 34    // GP2Y1010AU0F Pin 5 (Analog output - ADC1, safe with WiFi)

// --- Sensor, LCD & Timer Objects ---
LiquidCrystal_I2C lcd(0x27, 16, 2);
DHT dht(DHTPIN, DHTTYPE);
BlynkTimer timer;
bool alertSent = false;

// Custom degree (°) and micro (µ) symbols
byte degreeSymbol[8] = {
  0b00110, 0b01001, 0b01001, 0b00110,
  0b00000, 0b00000, 0b00000, 0b00000
};

byte microSymbol[8] = {
  0b00000, 0b10010, 0b10010, 0b10010,
  0b11100, 0b10000, 0b10000, 0b00000
};

// GP2Y1010AU0F Timing (microseconds)
const int samplingTime = 280;
const int deltaTime = 40;
const int sleepTime = 9680;
const float dividerRatio = 1.5;

float readSingleDustSample() {
  digitalWrite(DUST_LED_PIN, LOW);
  delayMicroseconds(samplingTime);

  int rawADC = analogRead(DUST_VO_PIN);

  delayMicroseconds(deltaTime);
  digitalWrite(DUST_LED_PIN, HIGH);
  delayMicroseconds(sleepTime);

  float calcVoltage = rawADC * (3.3 / 4095.0) * dividerRatio;
  float dustDensity = (0.17 * calcVoltage - 0.1) * 1000.0;

  return (dustDensity < 0) ? 0.0 : dustDensity;
}

void readAndSendSensors() {
  // 1. Average 10 dust samples
  float dustSum = 0;
  for (int i = 0; i < 10; i++) {
    dustSum += readSingleDustSample();
  }
  int dust = round(dustSum / 10.0);

  // 2. Read DHT11
  int humidity = dht.readHumidity();
  int temp = dht.readTemperature();

  if (isnan(humidity) || isnan(temp)) {
    Serial.println("Failed to read from DHT11!");
    lcd.setCursor(0, 0);
    lcd.print("DHT11 Error!    ");
    return;
  }

  // 3. Update LCD Display
  lcd.setCursor(0, 0);
  lcd.print("Temp:");
  lcd.print(temp);
  lcd.write(0); // °
  lcd.print(" Hum:");
  lcd.print(humidity);
  lcd.print("%RH ");

  lcd.setCursor(0, 1);
  lcd.print("Dust: ");
  lcd.print(dust);
  lcd.write(1); // µ
  lcd.print("g/m3    ");

  // 4. Send data to Blynk Virtual Pins (V3, V1, V2)
  Blynk.virtualWrite(V3, temp);
  Blynk.virtualWrite(V1, humidity);
  Blynk.virtualWrite(V2, dust);

  // 5. Trigger Blynk Notification when dust exceeds 100 µg/m³
  if (dust > 50 && !alertSent) {
    Blynk.logEvent("high_dust", String("High dust detected: ") + dust + " µg/m³");
    alertSent = true;
  } else if (dust <= 0) {
    alertSent = false;
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(DUST_LED_PIN, OUTPUT);
  digitalWrite(DUST_LED_PIN, HIGH);

  dht.begin();
  lcd.init();
  lcd.backlight();

  lcd.createChar(0, degreeSymbol);
  lcd.createChar(1, microSymbol);

  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");
  
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Blynk Connected!");
  delay(1000);
  lcd.clear();
  timer.setInterval(2500L, readAndSendSensors);
}

void loop() {
  Blynk.run();
  timer.run();
}