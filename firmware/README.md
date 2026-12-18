# Firmware ESP32 - Smart Parking System

Kode Arduino IDE untuk ESP32 yang mengatur deteksi 3 slot parkir (HC-SR04), gerbang masuk/keluar otomatis (IR + Servo), layar OLED SSD1306 I2C, dan pengiriman telemetry real-time via WebSocket.

## Library yang Harus Diinstall (Arduino Library Manager)

Pastikan library berikut terinstall di Arduino IDE:
1. **ESP32Servo** (oleh Kevin Harrington / John K. Bennett)
2. **Adafruit SSD1306** (oleh Adafruit)
3. **Adafruit GFX Library** (oleh Adafruit — biasanya otomatis terinstall sebagai dependency)
4. **WebSockets** (oleh Markus Sattler — untuk `#include <WebSocketsClient.h>`)

> Library bawaan ESP32 Core (`WiFi.h`, `Wire.h`) sudah tersedia otomatis jika board ESP32 sudah terpasang.

## Pengaturan Sebelum Compile (`config.h`)

Buka [config.h](./config.h) dan sesuaikan bagian berikut:
1. **WiFi & Server**:
   - `WIFI_SSID` & `WIFI_PASSWORD`
   - `WS_HOST` (alamat IP laptop/PC yang nanti menjalankan backend Node.js)
   - `WS_PORT` (default `3000`)
2. **Kalibrasi Tinggi Sensor Slot**:
   - `SLOT_MIN_DISTANCE_CM` (default `2`)
   - `SLOT_MAX_DISTANCE_CM` (default `12`) — ukur jarak di Serial Monitor saat slot kosong vs saat ada mobil, lalu atur batas ini agar berada di tengah-tengahnya.
3. **Alamat I2C OLED**:
   - `OLED_I2C_ADDR` (default `0x3C`, ubah jika hasil `scanI2C()` berbeda).

## Catatan Pengujian

- **Offline-safe**: Jika server WebSocket/web belum dijalankan, ESP32 tetap bisa mengoperasikan sensor, palang servo, dan layar OLED secara lokal tanpa hang.
- **Power Servo**: Jika ESP32 tiba-tiba restart saat kedua servo bergerak bersamaan, gunakan catu daya eksternal 5V untuk servo dan gabungkan jalur `GND` ke ESP32.

## Simulasi di Wokwi (`diagram.json`)

File [diagram.json](./diagram.json) dan [libraries.txt](./libraries.txt) sudah disiapkan agar bisa langsung disimulasikan di **Wokwi**:
1. Di `wokwi.com`, buat proyek **ESP32** baru, lalu copy isi semua file di folder `firmware/` (`firmware.ino`, `config.h`, `sensors.h`, `gates.h`, `display.h`, `network.h`, `diagram.json`, dan `libraries.txt`).
2. Untuk simulasi WiFi di Wokwi, ubah di `config.h`:
   - `WIFI_SSID` menjadi `"Wokwi-GUEST"`
   - `WIFI_PASSWORD` menjadi `""`
3. **Cara tes sensor**:
   - **Slot Parkir (`us1`, `us2`, `us3`)**: Klik sensor HC-SR04 saat simulasi berjalan, lalu geser slider jarak di bawah `12 cm` untuk mensimulasikan mobil terparkir.
   - **IR Gerbang Masuk (`irIn`) & Keluar (`irExit`)**: Karena Wokwi belum memiliki komponen IR obstacle bawaan, digunakan **Slide Switch**. Posisi awal di kiri (`3V3` = `HIGH` / kosong); klik/geser switch ke kanan (`GND` = `LOW`) untuk mensimulasikan kendaraan terdeteksi, lalu geser kembali ke kiri saat kendaraan sudah lewat.
