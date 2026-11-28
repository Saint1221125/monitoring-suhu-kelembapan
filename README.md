# Greenhouse Kentang: ESP32 → Firebase → Dashboard statis

File:
- `greenhouse_node.ino`: firmware ESP32 (sama untuk 4 board, beda `BOARD_ID` saja)
- `index.html`: dashboard statis, 4 board tampil sekaligus
- `database.rules.json`: aturan keamanan Realtime Database

## 1. Setup Firebase (sekali saja)
1. Buka https://console.firebase.google.com → **Add project**.
2. **Build → Realtime Database → Create database**. Pilih region **Singapore (asia-southeast1)**, mode **locked**.
3. Tab **Rules** → tempel isi `database.rules.json` → **Publish**.
4. Salin URL database di bagian atas tab **Data**
   (bentuknya `https://xxxx-default-rtdb.asia-southeast1.firebasedatabase.app`).

## 2. Flash ESP32
1. Arduino IDE → install library **DHT sensor library** (Adafruit) dan **Adafruit Unified Sensor**.
2. Buka `greenhouse_node.ino`, isi `WIFI_SSID`, `WIFI_PASS`, `DB_URL`.
3. Set `BOARD_ID` = `board1` untuk board pertama, upload. Ulangi dengan `board2`, `board3`, `board4`.
4. Buka Serial Monitor (115200). Kalau muncul `POST 200`, datanya sudah masuk. Cek juga di tab **Data** Firebase.

### Wiring per board
| Komponen | Pin ESP32 |
|---|---|
| DHT22 data | GPIO 4 (pull-up 10k ke 3.3V kalau modulnya belum ada resistor) |
| Soil sensor (AOUT) | GPIO 34 (ADC1) |
| VCC sensor | 3.3V |
| GND | GND |

### Kalibrasi soil sensor
1. Upload dulu dengan nilai default, buka Serial Monitor, lihat nilai `raw`.
2. Sensor di udara (kering) → catat `raw`, isi ke `SOIL_AIR`.
3. Ujung sensor dicelup air (jangan sampai bagian elektroniknya terendam) → catat `raw`, isi ke `SOIL_WATER`.
4. Upload ulang. Idealnya kalibrasi tiap sensor sendiri, karena nilainya beda antar unit.

## 3. Dashboard
1. Buka `index.html`, ganti `dbUrl` di bagian `CONFIG` dengan URL database kamu. Nama bedengan dan batas warna juga bisa diubah di situ.
2. Tes lokal: buka file-nya langsung di browser.
3. Hosting gratis (Firebase Hosting):
   ```
   npm install -g firebase-tools
   firebase login
   firebase init hosting     # public directory: public, single-page app: No
   # taruh index.html di folder public/
   firebase deploy
   ```
   Hasilnya `https://nama-project.web.app`, bisa dibuka dari HP.

## Catatan
- **Keamanan**: rules di atas membolehkan siapa pun yang tahu URL database baca data dan menambah entri baru (dengan validasi, dan entri lama tidak bisa ditimpa). Untuk data suhu greenhouse ini risikonya kecil, tapi jangan taruh data sensitif di database yang sama. Kalau mau lebih ketat, bisa ditambah Firebase Authentication.
- **Ukuran data**: 4 board × 1 data/menit ≈ 5.700 entri per hari (sekitar 0,5 MB). Free tier 1 GB cukup lama, tapi sesekali hapus data lama dari tab Data.
- **Status offline**: kalau sebuah board tidak kirim data selama 5 menit, kartunya jadi abu-abu dan ditandai Offline.
- **Sensor tanah bukan segalanya**: satu sensor mewakili titik kecil. Taruh di kedalaman akar (sekitar 10-15 cm) dan jangan terlalu dekat selang penyiraman supaya pembacaannya representatif.
