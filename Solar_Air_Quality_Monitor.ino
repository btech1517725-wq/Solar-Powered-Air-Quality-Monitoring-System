/*
  Solar-Powered Air Quality Monitoring System
  Controller : ESP32-WROOM-32
  Sensors    : PMS5003 (PM2.5, UART1), MH-Z19B (CO2, UART2), SHT31 (Temp/Humidity, I2C)
  Power      : 6V 5W Solar -> TP4056 -> 3.7V 5000mAh Li-ion -> MT3608 (5V) -> AMS1117 (3.3V)
*/

#include <Wire.h>
#include <Adafruit_SHT31.h>

#define PMS_RX 16
#define PMS_TX 17
#define CO2_RX 26
#define CO2_TX 27

HardwareSerial pmsSerial(1);
HardwareSerial co2Serial(2);
Adafruit_SHT31 sht31 = Adafruit_SHT31();

// ---------- PMS5003 : PM2.5 ----------
int readPM25() {
  static uint8_t buf[32];
  while (pmsSerial.available()) {
    if (pmsSerial.read() != 0x42) continue;
    if (!pmsSerial.available() || pmsSerial.read() != 0x4D) continue;
    buf[0] = 0x42; buf[1] = 0x4D;
    int n = pmsSerial.readBytes(buf + 2, 30);
    if (n < 30) return -1;
    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) sum += buf[i];
    uint16_t checksum = (buf[30] << 8) | buf[31];
    if (sum != checksum) return -1;
    return (buf[12] << 8) | buf[13];   // PM2.5 atmospheric, ug/m3
  }
  return -1;
}

// ---------- MH-Z19B : CO2 ----------
int readCO2() {
  uint8_t cmd[9] = {0xFF, 0x01, 0x86, 0, 0, 0, 0, 0, 0x79};
  uint8_t resp[9];
  co2Serial.write(cmd, 9);
  delay(100);
  if (co2Serial.readBytes(resp, 9) < 9) return -1;
  if (resp[0] != 0xFF || resp[1] != 0x86) return -1;
  return (resp[2] << 8) | resp[3];     // CO2, ppm
}

// ---------- AQI Calculation (CPCB, India) ----------
float calculateAQI(float pm25) {
  if (pm25 <= 30)  return pm25 * 50.0 / 30.0;
  if (pm25 <= 60)  return 50  + (pm25 - 30)  * 50.0  / 30.0;
  if (pm25 <= 90)  return 100 + (pm25 - 60)  * 100.0 / 30.0;
  if (pm25 <= 120) return 200 + (pm25 - 90)  * 100.0 / 30.0;
  if (pm25 <= 250) return 300 + (pm25 - 120) * 100.0 / 130.0;
  return 400 + (pm25 - 250) * 100.0 / 130.0;
}

String aqiCategory(float aqi) {
  if (aqi <= 50)  return "Good";
  if (aqi <= 100) return "Satisfactory";
  if (aqi <= 200) return "Moderate";
  if (aqi <= 300) return "Poor";
  if (aqi <= 400) return "Very Poor";
  return "Severe";
}

void setup() {
  Serial.begin(115200);
  pmsSerial.begin(9600, SERIAL_8N1, PMS_RX, PMS_TX);
  co2Serial.begin(9600, SERIAL_8N1, CO2_RX, CO2_TX);
  Wire.begin(21, 22);                  // SDA, SCL
  if (!sht31.begin(0x44)) {
    Serial.println("SHT31 not found!");
  }
  Serial.println("Solar Air Quality Monitor Started");
}

void loop() {
  int pm25 = readPM25();
  int co2  = readCO2();
  float temp = sht31.readTemperature();
  float hum  = sht31.readHumidity();

  Serial.print("PM2.5: ");
  if (pm25 >= 0) { Serial.print(pm25); Serial.print(" ug/m3"); }
  else           { Serial.print("No Data"); }
  Serial.print(" | ");

  Serial.print("AQI: ");
  if (pm25 >= 0) {
    float aqi = calculateAQI(pm25);
    Serial.print(aqi, 0);
    Serial.print(" (");
    Serial.print(aqiCategory(aqi));
    Serial.print(")");
  } else {
    Serial.print("No Data");
  }
  Serial.print(" | ");

  Serial.print("CO2: ");
  if (co2 >= 0) { Serial.print(co2); Serial.print(" ppm"); }
  else          { Serial.print("No Data"); }
  Serial.print(" | ");

  Serial.print("Temp: ");
  if (!isnan(temp)) { Serial.print(temp); Serial.print(" C"); }
  else
