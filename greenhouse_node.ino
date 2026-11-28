/*
  Greenhouse node - ESP32 + DHT22 + soil moisture (capacitive)
  Kirim data ke Firebase Realtime Database lewat REST (tanpa library Firebase).

  Library yang dibutuhkan (Library Manager Arduino IDE):
    - "DHT sensor library" by Adafruit
    - "Adafruit Unified Sensor"
  Board: "ESP32 Dev Module" (atau sesuai board kamu)

  Upload kode yang SAMA ke 4 board, cukup ganti BOARD_ID (board1..board4).
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <DHT.h>

// ================== KONFIGURASI ==================
const char* WIFI_SSID = "NAMA_WIFI";
const char* WIFI_PASS = "PASSWORD_WIFI";

// URL Realtime Database, tanpa slash di akhir.
// Contoh: https://greenhouse-kentang-default-rtdb.asia-southeast1.firebasedatabase.app
const char* DB_URL = "https://PROJECT-ID-default-rtdb.REGION.firebasedatabase.app";

// Ganti per board: "board1", "board2", "board3", "board4"
const char* BOARD_ID = "board1";

// Pin
#define DHT_PIN   4      // data DHT22
#define DHT_TYPE  DHT22
#define SOIL_PIN  34     // HARUS pin ADC1 (GPIO 32-39), jangan ADC2 karena bentrok dengan WiFi

// Kalibrasi soil sensor (nilai ADC mentah 0-4095)
// Ukur sendiri: baca nilai saat sensor di udara (kering) dan saat dicelup air.
const int SOIL_AIR   = 3200;   // nilai di udara  -> 0%
const int SOIL_WATER = 1400;   // nilai di air    -> 100%

// Interval kirim data
const unsigned long INTERVAL_MS = 60UL * 1000UL;   // 1 menit
// ==================================================

DHT dht(DHT_PIN, DHT_TYPE);
unsigned long lastSend = 0;
bool firstRun = true;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.printf("Connecting WiFi %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected, IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi gagal, coba lagi nanti");
  }
}

int readSoilRaw() {
  // rata-rata 10 sampel biar stabil
  long sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(SOIL_PIN);
    delay(10);
  }
  return sum / 10;
}

float soilPercent(int raw) {
  float pct = (float)(SOIL_AIR - raw) * 100.0f / (float)(SOIL_AIR - SOIL_WATER);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return pct;
}

bool sendReading(float temp, float hum, float soil, int soilRaw) {
  if (WiFi.status() != WL_CONNECTED) return false;

  // Timestamp diisi server Firebase, jadi nggak perlu NTP.
  char body[200];
  snprintf(body, sizeof(body),
           "{\"temp\":%.1f,\"hum\":%.1f,\"soil\":%.0f,\"raw\":%d,\"ts\":{\".sv\":\"timestamp\"}}",
           temp, hum, soil, soilRaw);

  String url = String(DB_URL) + "/boards/" + BOARD_ID + ".json";

  // setInsecure(): tidak verifikasi sertifikat. Cukup untuk data sensor,
  // tapi kalau mau lebih aman, pakai setCACert() dengan root CA Google.
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, url)) return false;
  http.addHeader("Content-Type", "application/json");

  int code = http.POST(body);   // POST = bikin entri baru (push id otomatis)
  Serial.printf("POST %d  %s\n", code, body);
  http.end();

  return code == 200;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  analogReadResolution(12);
  analogSetPinAttenuation(SOIL_PIN, ADC_11db);   // range 0 - ~3.3V
  dht.begin();

  connectWiFi();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
    // kalau WiFi mati terus, restart saja
    if (WiFi.status() != WL_CONNECTED && millis() > 10UL * 60UL * 1000UL) {
      ESP.restart();
    }
  }

  if (firstRun || millis() - lastSend >= INTERVAL_MS) {
    firstRun = false;
    lastSend = millis();

    // DHT22 kadang gagal baca, coba sampai 3 kali (jeda minimal 2 detik)
    float t = NAN, h = NAN;
    for (int i = 0; i < 3; i++) {
      t = dht.readTemperature();
      h = dht.readHumidity();
      if (!isnan(t) && !isnan(h)) break;
      delay(2100);
    }

    int soilRaw = readSoilRaw();
    float soil = soilPercent(soilRaw);

    if (isnan(t) || isnan(h)) {
      Serial.println("DHT22 gagal dibaca, skip kirim");
    } else {
      Serial.printf("T=%.1fC  H=%.1f%%  Soil=%.0f%% (raw %d)\n", t, h, soil, soilRaw);
      if (!sendReading(t, h, soil, soilRaw)) {
        Serial.println("Gagal kirim ke Firebase");
      }
    }
  }

  delay(200);
}
