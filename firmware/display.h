#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"
#include "sensors.h"
#include "gates.h"

class ParkingDisplay {
public:
  ParkingDisplay()
    : oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET),
      initialized(false),
      lastRenderMs(0) {}

  bool init() {
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
      Serial.println("[OLED] Gagal inisialisasi SSD1306! Cek wiring SDA/SCL & alamat 0x3C.");
      initialized = false;
      return false;
    }

    initialized = true;
    oled.setTextWrap(false);
    showBootScreen();
    return true;
  }

  void showBootScreen() {
    if (!initialized) return;
    animateProgress(0, 30, "Booting...", 450);
  }

  void animateProgress(uint8_t fromPct, uint8_t toPct, const char* statusText, uint16_t durationMs) {
    if (!initialized) return;
    if (toPct < fromPct) toPct = fromPct;

    const uint8_t steps = (toPct > fromPct) ? (toPct - fromPct) : 1;
    const uint16_t stepDelay = durationMs / steps;

    for (uint8_t pct = fromPct; pct <= toPct; pct++) {
      renderLoadingFrame(pct, statusText);
      if (pct < toPct && stepDelay > 0) {
        delay(stepDelay);
      }
    }
  }

  void update(
    unsigned long now,
    bool forceRender,
    const ParkingSensors& sensors,
    const GateController& gates,
    bool wifiConnected,
    bool wsConnected
  ) {
    if (!initialized) return;
    if (!forceRender && (now - lastRenderMs < DISPLAY_REFRESH_MS)) return;
    lastRenderMs = now;

    oled.clearDisplay();

    // 1. Header bar (y = 0..11)
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 1);
    oled.print("SMART PARKING");

    if (wsConnected) {
      oled.setCursor(90, 1);
      oled.print("WEB OK");
    } else if (wifiConnected) {
      oled.setCursor(96, 1);
      oled.print("WIFI");
    } else {
      oled.setCursor(84, 1);
      oled.print("OFFLINE");
    }
    oled.drawFastHLine(0, 11, SCREEN_WIDTH, SSD1306_WHITE);

    // 2. Kapasitas / Peringatan Penuh (y = 14..31)
    int available = sensors.getAvailableCount();
    if (gates.isFullDenied()) {
      oled.fillRect(2, 14, 124, 16, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
      oled.setTextSize(1);
      oled.setCursor(25, 18);
      oled.print("PARKIR PENUH!");
    } else {
      oled.setTextColor(SSD1306_WHITE);
      oled.setTextSize(1);
      oled.setCursor(2, 18);
      oled.print("SLOT:");

      oled.setTextSize(2);
      oled.setCursor(38, 14);
      oled.print(available);
      oled.print("/");
      oled.print(TOTAL_SLOTS);

      oled.setTextSize(1);
      oled.setCursor(84, 18);
      oled.print(available == 0 ? "PENUH" : "KOSONG");
    }

    // 3. Kotak Status Per Slot (y = 34..51)
    const int boxX[TOTAL_SLOTS] = { 2, 45, 88 };
    const int boxW = 38;
    const int boxY = 34;
    const int boxH = 18;

    oled.setTextSize(1);
    for (uint8_t i = 0; i < TOTAL_SLOTS; i++) {
      const SlotInfo& slot = sensors.getSlot(i);
      if (slot.sensorError) {
        oled.drawRoundRect(boxX[i], boxY, boxW, boxH, 3, SSD1306_WHITE);
        oled.setTextColor(SSD1306_WHITE);
        oled.setCursor(boxX[i] + 7, boxY + 5);
        oled.print(slot.id);
        oled.print(":ERR");
      } else if (slot.occupied) {
        oled.fillRoundRect(boxX[i], boxY, boxW, boxH, 3, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
        oled.setCursor(boxX[i] + 4, boxY + 5);
        oled.print(slot.id);
        oled.print(":ISI");
      } else {
        oled.drawRoundRect(boxX[i], boxY, boxW, boxH, 3, SSD1306_WHITE);
        oled.setTextColor(SSD1306_WHITE);
        oled.setCursor(boxX[i] + 7, boxY + 5);
        oled.print(slot.id);
        oled.print(":OK");
      }
    }

    // 4. Status Gerbang (y = 55..63)
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setCursor(2, 55);
    oled.print("IN:");
    if (gates.isEntryOpen()) {
      oled.print("BUKA");
    } else if (gates.isFullDenied()) {
      oled.print("TOLAK");
    } else {
      oled.print("TUTUP");
    }

    oled.setCursor(70, 55);
    oled.print("OUT:");
    oled.print(gates.isExitOpen() ? "BUKA" : "TUTUP");

    flushDisplay();
  }

private:
  Adafruit_SSD1306 oled;
  bool initialized;
  unsigned long lastRenderMs;

  void renderLoadingFrame(uint8_t pct, const char* statusText) {
    oled.clearDisplay();

    // Header dengan badge [P]
    oled.fillRoundRect(4, 1, 15, 13, 2, SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_BLACK);
    oled.setCursor(9, 4);
    oled.print("P");

    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(25, 4);
    oled.print("SMART PARKING");
    oled.drawFastHLine(0, 15, SCREEN_WIDTH, SSD1306_WHITE);

    // Mini mobil bergerak di atas garis lintasan
    int carX = 10 + ((90 * pct) / 100);
    oled.fillRoundRect(carX + 3, 21, 10, 4, 1, SSD1306_WHITE);
    oled.fillRoundRect(carX, 24, 18, 5, 2, SSD1306_WHITE);
    oled.fillCircle(carX + 4, 30, 2, SSD1306_WHITE);
    oled.fillCircle(carX + 13, 30, 2, SSD1306_WHITE);
    for (int x = 10; x < 118; x += 8) {
      oled.drawFastHLine(x, 33, 4, SSD1306_WHITE);
    }

    // Progress bar
    oled.drawRoundRect(10, 38, 108, 10, 3, SSD1306_WHITE);
    int fillW = (104 * pct) / 100;
    if (fillW > 0) {
      oled.fillRoundRect(12, 40, fillW, 6, 2, SSD1306_WHITE);
    }

    // Label tahap & persentase
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(10, 53);
    oled.print(statusText ? statusText : "Loading...");

    oled.setCursor(98, 53);
    if (pct < 10) oled.print("  ");
    else if (pct < 100) oled.print(" ");
    oled.print(pct);
    oled.print("%");

    flushDisplay();
  }

  void flushDisplay() {
#if OLED_DRIVER_SH1106
    const uint8_t* buf = oled.getBuffer();
    const uint8_t pages = SCREEN_HEIGHT / 8;
    const uint8_t colStart = OLED_SH1106_COL_OFFSET;
    const uint8_t colLow = colStart & 0x0F;
    const uint8_t colHigh = 0x10 | ((colStart >> 4) & 0x0F);

    for (uint8_t page = 0; page < pages; page++) {
      oled.ssd1306_command(0xB0 + page);
      oled.ssd1306_command(colLow);
      oled.ssd1306_command(colHigh);

      const uint8_t* pagePtr = buf + ((size_t)page * SCREEN_WIDTH);
      for (uint8_t col = 0; col < SCREEN_WIDTH; col += 32) {
        Wire.beginTransmission(OLED_I2C_ADDR);
        Wire.write(0x40);
        Wire.write(pagePtr + col, 32);
        Wire.endTransmission();
      }
    }
#else
    oled.display();
#endif
  }
};

#endif // DISPLAY_H
