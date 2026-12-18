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
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setCursor(16, 18);
    oled.println("SMART PARKING");
    oled.setCursor(14, 34);
    oled.println("Inisialisasi...");
    oled.display();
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
    oled.print("SMART PARK");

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

    oled.display();
  }

private:
  Adafruit_SSD1306 oled;
  bool initialized;
  unsigned long lastRenderMs;
};

#endif // DISPLAY_H
