# Smart Parking System (ESP32 + Real-Time Web)

Sistem monitoring parkir pintar berbasis ESP32 dengan 3 slot ultrasonik, gerbang masuk/keluar otomatis (IR + Servo), OLED SSD1306 lokal, dan dashboard web real-time via WebSocket.

## Struktur Project

- `firmware/` — Source code Arduino IDE untuk ESP32 + diagram simulasi Wokwi ([README firmware](./firmware/README.md))
- `server/` — Backend Node.js (`Express` + `ws`) yang menerima telemetry ESP32 dan menyiarkan update real-time ke browser
- `web/` — Dashboard web monitoring (`index.html`, `style.css`, `app.js`)

## Cara Menjalankan Server & Web Dashboard

1. Masuk ke folder `server` dan install dependency (jika belum):
   ```bash
   cd server
   npm install
   ```
2. Jalankan server:
   ```bash
   npm start
   ```
3. Server akan menampilkan alamat localhost dan IP LAN kamu, misalnya:
   - Buka dashboard di browser: `http://localhost:3000`
   - Salin IP LAN (mis. `192.168.1.10`) ke `WS_HOST` di [firmware/config.h](./firmware/config.h) agar ESP32 terhubung ke server.

## Cara Menjalankan dengan Docker Compose

Dari folder root project:

```bash
docker compose up -d --build
```

- Dashboard & WebSocket server akan berjalan di port `3000` (`http://localhost:3000`).
- Untuk melihat log: `docker compose logs -f`
- Untuk menghentikan: `docker compose down`

## Simulasi Testing Tanpa Hardware (Opsional)

Saat server berjalan, kamu juga bisa mengetes tampilan dashboard dengan mengirim telemetry contoh lewat `curl`:

```bash
curl -X POST http://localhost:3000/api/simulate \
  -H "Content-Type: application/json" \
  -d '{"type":"telemetry","device":"esp32-parking-01","uptimeMs":15000,"available":2,"total":3,"fullDenied":false,"slots":[{"id":1,"occupied":true,"distanceCm":6,"error":false},{"id":2,"occupied":false,"distanceCm":32,"error":false},{"id":3,"occupied":false,"distanceCm":35,"error":false}],"gates":{"entry":"OPEN","exit":"CLOSED"},"event":"ENTRY_OPENED"}'
```
