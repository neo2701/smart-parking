#include "config.h"
#include "sensors.h"
#include "gates.h"
#include "display.h"
#include "network.h"

ParkingSensors sensors;
GateController gates;
ParkingDisplay display;
ParkingNetwork network;

unsigned long lastHeartbeatMs = 0;
unsigned long lastSerialLogMs = 0;

void printSerialStatus(const char* eventName) {
  Serial.print("[STATUS] Slot(");
  Serial.print(sensors.getAvailableCount());
  Serial.print("/");
  Serial.print(TOTAL_SLOTS);
  Serial.print(") ");

  for (uint8_t i = 0; i < TOTAL_SLOTS; i++) {
    const SlotInfo& s = sensors.getSlot(i);
    Serial.print("S");
    Serial.print(s.id);
    Serial.print(":");
    if (s.sensorError) {
      Serial.print("ERR");
    } else {
      Serial.print(s.occupied ? "ISI" : "OK");
      Serial.print("(");
      Serial.print(s.lastDistanceCm);
      Serial.print("cm)");
    }
    if (i < TOTAL_SLOTS - 1) Serial.print(" ");
  }

  Serial.print(" | IR_IN:");
  Serial.print(sensors.isEntryIrBlocked() ? "BLK" : "CLR");
  Serial.print(" IR_OUT:");
  Serial.print(sensors.isExitIrBlocked() ? "BLK" : "CLR");

  Serial.print(" | GATE_IN:");
  Serial.print(gates.isEntryOpen() ? "OPEN" : (gates.isFullDenied() ? "DENY" : "CLSD"));
  Serial.print(" GATE_OUT:");
  Serial.print(gates.isExitOpen() ? "OPEN" : "CLSD");

  Serial.print(" | WS:");
  Serial.print(network.isWsConnected() ? "ON" : "OFF");

  if (eventName && eventName[0] != '\0') {
    Serial.print(" | EVT:");
    Serial.print(eventName);
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== ESP32 SMART PARKING SYSTEM ===");

  display.init();
  sensors.init();
  display.animateProgress(31, 60, "Cek Sensor...", 450);

  gates.init();
  display.animateProgress(61, 85, "Kalibrasi Gate", 450);

  network.init();
  display.animateProgress(86, 100, "Koneksi WiFi", 450);

  display.animateProgress(100, 100, "Sistem Siap!", 0);
  delay(450);

  Serial.println("[INIT] Sistem siap. Menjalankan loop non-blocking...");
}

void loop() {
  unsigned long now = millis();

  // 1. Update pembacaan sensor ultrasonik & IR
  sensors.update(now);

  // 2. Update state machine gerbang masuk & keluar
  gates.update(
    now,
    sensors.isEntryIrBlocked(),
    sensors.isExitIrBlocked(),
    sensors.getAvailableCount()
  );

  // 3. Jaga koneksi WiFi & WebSocket serta proses perintah manual dari web
  network.update(now);

  bool manualOpen = false;
  if (network.consumeEntryCommand(manualOpen)) {
    gates.setEntryManual(manualOpen, sensors.isEntryIrBlocked());
  }
  if (network.consumeExitCommand(manualOpen)) {
    gates.setExitManual(manualOpen, sensors.isExitIrBlocked());
  }

  // 4. Deteksi perubahan status atau heartbeat berkala
  bool slotChanged = sensors.consumeSlotChanged();
  bool gateChanged = gates.consumeStateChanged();
  bool wsJustConnected = network.consumeJustConnected();
  const char* gateEvent = gates.consumeEvent();

  bool anyChange = slotChanged || gateChanged || wsJustConnected;
  bool heartbeatDue = (now - lastHeartbeatMs >= WS_HEARTBEAT_MS);

  const char* eventName = "";
  if (wsJustConnected) {
    eventName = "DEVICE_CONNECTED";
  } else if (gateEvent[0] != '\0') {
    eventName = gateEvent;
  } else if (slotChanged) {
    eventName = "SLOT_UPDATED";
  } else if (heartbeatDue) {
    eventName = "HEARTBEAT";
  }

  if (anyChange || heartbeatDue) {
    if (network.isWsConnected()) {
      network.sendTelemetry(now, sensors, gates, eventName);
    }
    if (heartbeatDue || anyChange) {
      lastHeartbeatMs = now;
    }
  }

  // 5. Refresh OLED I2C
  display.update(
    now,
    anyChange,
    sensors,
    gates,
    network.isWifiConnected(),
    network.isWsConnected()
  );

  // 6. Log ke Serial Monitor saat ada perubahan atau tiap SERIAL_LOG_INTERVAL_MS
  if (anyChange || (now - lastSerialLogMs >= SERIAL_LOG_INTERVAL_MS)) {
    lastSerialLogMs = now;
    printSerialStatus(anyChange ? eventName : "");
  }
}
