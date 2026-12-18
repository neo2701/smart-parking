#ifndef CONFIG_H
#define CONFIG_H

// ================= WIFI & WEBSOCKET SERVER =================
// Ganti dengan nama WiFi & password kamu
#define WIFI_SSID               "Xenom"
#define WIFI_PASSWORD           "101010101111"

// IP laptop/server atau domain Cloudflare Tunnel (tanpa http:// atau wss://)
#define WS_HOST                 "iot-parking.nxx.my.id"
#define WS_PORT                 80
#define WS_PATH                 "/ws/esp32"
#define WS_USE_SSL              false  // Ubah ke true jika pakai HTTPS/Cloudflare Tunnel (port 443)
#define WS_DEBUG                true   // Tampilkan detail debug DNS/SSL/WebSocket di Serial Monitor
#define DEVICE_ID               "esp32-parking-device"

// ================= PIN DEFINITIONS =================
// Servos
#define SERVO_IN_PIN            22
#define SERVO_EXIT_PIN          23

// I2C Display (OLED 128x64: SSD1306 0.96" GM009605v4.3 atau SH1106 1.3")
#define I2C_SDA_PIN             21
#define I2C_SCL_PIN             19
#define SCREEN_WIDTH            128
#define SCREEN_HEIGHT           64
#define OLED_RESET              -1
#define OLED_I2C_ADDR           0x3C
#define OLED_DRIVER_SH1106      false // false untuk 0.96" SSD1306 (GM009605v4.3) / Wokwi; true untuk 1.3" SH1106
#define OLED_SH1106_COL_OFFSET  2     // Offset kolom jika OLED_DRIVER_SH1106 = true

// HC-SR04 Ultrasonic Sensors (Slot 1 - Slot 3)
#define TRIG_1                  18
#define ECHO_1                  34   // Input-only pin

#define TRIG_2                  17
#define ECHO_2                  35   // Input-only pin

#define TRIG_3                  16
#define ECHO_3                  32

// IR Obstacle Sensors (Active LOW)
#define IR_1_PIN                33   // Gerbang Masuk
#define IR_2_PIN                27   // Gerbang Keluar

// ================= KALIBRASI SENSOR SLOT =================
// Ubah nilai ini sesuai tinggi pemasangan HC-SR04 di maket/parkiran kamu.
// Contoh: jika tinggi atap slot = 15 cm dan tinggi mobil mainan = 6 cm,
// maka saat kosong terbaca ~14-15 cm dan saat ada mobil terbaca ~6-9 cm.
// Set SLOT_MAX_DISTANCE_CM = 11 agar hanya mendeteksi ketika ada mobil.
#define TOTAL_SLOTS             3
#define SLOT_MIN_DISTANCE_CM    2    // Jarak minimum valid (hindari noise 0/1 cm)
#define SLOT_MAX_DISTANCE_CM    6   // Batas maksimum jarak dianggap TERISI (cm)

// Waktu konfirmasi perubahan status slot (ms) agar tidak berkedip saat ada gangguan sesaat
#define SLOT_DEBOUNCE_MS        800
// Jeda antar pembacaan ultrasonic (ms) untuk mencegah cross-talk antar sensor
#define US_STAGGER_MS           40
// Timeout pulseIn ultrasonic dalam mikrodetik (25000 us ~= 4.2 meter)
#define ULTRASONIC_TIMEOUT_US   25000
// Jumlah error berturut-turut sebelum slot ditandai error sensor
#define SENSOR_MAX_ERR_COUNT    10

// ================= KONFIGURASI GERBANG (SERVO) =================
#define GATE_CLOSED_ANGLE       0
#define GATE_OPEN_ANGLE         90
#define GATE2_CLOSED_ANGLE      90
#define GATE2_OPEN_ANGLE        0
#define GATE_MIN_OPEN_MS        1500 // Durasi minimal palang terbuka (ms)
#define GATE_CLOSE_DELAY_MS     2000 // Jeda setelah IR clear sebelum palang menutup (ms)
#define FULL_DENY_COOLDOWN_MS   3000 // Cooldown notifikasi penuh saat mobil menunggu di IR1

// ================= INTERVAL SISTEM =================
#define DISPLAY_REFRESH_MS      250
#define WS_HEARTBEAT_MS         5000
#define WIFI_RETRY_INTERVAL_MS  10000
#define SERIAL_LOG_INTERVAL_MS  1000

#endif // CONFIG_H
