#ifndef NETWORK_H
#define NETWORK_H

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "config.h"

// Aktifkan log internal library WebSockets jika WS_DEBUG = true
#if WS_DEBUG && !defined(DEBUG_ESP_PORT)
#define DEBUG_ESP_PORT Serial
#endif

#include <WebSocketsClient.h>
#include "sensors.h"
#include "gates.h"

class ParkingNetwork {
public:
  void init() {
    instance = this;
    wifiWasConnected = false;
    wsStarted = false;
    wsConnected = false;
    pendingEntryCmd = false;
    pendingExitCmd = false;
    lastWifiRetryMs = 0;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("[WIFI] Menghubungkan ke ");
    Serial.println(WIFI_SSID);
  }

  void update(unsigned long now) {
    bool wifiNow = (WiFi.status() == WL_CONNECTED);

    if (wifiNow && !wifiWasConnected) {
      wifiWasConnected = true;
      Serial.print("[WIFI] Terhubung! IP ESP32: ");
      Serial.println(WiFi.localIP());
      startWebSocket();
    } else if (!wifiNow && wifiWasConnected) {
      wifiWasConnected = false;
      wsConnected = false;
      Serial.println("[WIFI] Koneksi terputus, mencoba reconnect...");
    }

    if (!wifiNow) {
      if (now - lastWifiRetryMs >= WIFI_RETRY_INTERVAL_MS) {
        lastWifiRetryMs = now;
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      }
      return;
    }

    if (wsStarted) {
      webSocket.loop();
    }
  }

  bool sendTelemetry(
    unsigned long now,
    const ParkingSensors& sensors,
    const GateController& gates,
    const char* eventName
  ) {
    if (!wsConnected) return false;

    const SlotInfo& s1 = sensors.getSlot(0);
    const SlotInfo& s2 = sensors.getSlot(1);
    const SlotInfo& s3 = sensors.getSlot(2);

    const char* entryStatus = gates.isEntryOpen() ? "OPEN" : "CLOSED";
    const char* exitStatus = gates.isExitOpen() ? "OPEN" : "CLOSED";
    const char* safeEvent = (eventName && eventName[0] != '\0') ? eventName : "HEARTBEAT";

    char payload[512];
    int written = snprintf(
      payload,
      sizeof(payload),
      "{\"type\":\"telemetry\",\"device\":\"%s\",\"uptimeMs\":%lu,"
      "\"available\":%d,\"total\":%d,\"fullDenied\":%s,"
      "\"slots\":["
        "{\"id\":%d,\"occupied\":%s,\"distanceCm\":%ld,\"error\":%s},"
        "{\"id\":%d,\"occupied\":%s,\"distanceCm\":%ld,\"error\":%s},"
        "{\"id\":%d,\"occupied\":%s,\"distanceCm\":%ld,\"error\":%s}"
      "],"
      "\"gates\":{\"entry\":\"%s\",\"exit\":\"%s\",\"entryManual\":%s,\"exitManual\":%s},"
      "\"event\":\"%s\"}",
      DEVICE_ID,
      now,
      sensors.getAvailableCount(),
      TOTAL_SLOTS,
      gates.isFullDenied() ? "true" : "false",
      s1.id, s1.occupied ? "true" : "false", s1.lastDistanceCm, s1.sensorError ? "true" : "false",
      s2.id, s2.occupied ? "true" : "false", s2.lastDistanceCm, s2.sensorError ? "true" : "false",
      s3.id, s3.occupied ? "true" : "false", s3.lastDistanceCm, s3.sensorError ? "true" : "false",
      entryStatus,
      exitStatus,
      gates.isEntryManual() ? "true" : "false",
      gates.isExitManual() ? "true" : "false",
      safeEvent
    );

    if (written <= 0 || written >= (int)sizeof(payload)) {
      Serial.println("[WS] Payload JSON melebihi buffer!");
      return false;
    }

    bool ok = webSocket.sendTXT(payload);
#if WS_DEBUG
    Serial.print("[WS-DBG] sendTXT (");
    Serial.print(written);
    Serial.print(" bytes, evt=");
    Serial.print(safeEvent);
    Serial.print(") -> ");
    Serial.println(ok ? "OK" : "GAGAL");
#endif
    return ok;
  }

  bool isWifiConnected() const {
    return WiFi.status() == WL_CONNECTED;
  }

  bool isWsConnected() const {
    return wsConnected;
  }

  bool consumeJustConnected() {
    bool flag = wsJustConnected;
    wsJustConnected = false;
    return flag;
  }

  bool consumeEntryCommand(bool& openOut) {
    if (!pendingEntryCmd) return false;
    pendingEntryCmd = false;
    openOut = pendingEntryOpen;
    return true;
  }

  bool consumeExitCommand(bool& openOut) {
    if (!pendingExitCmd) return false;
    pendingExitCmd = false;
    openOut = pendingExitOpen;
    return true;
  }

private:
  WebSocketsClient webSocket;
  bool wifiWasConnected;
  bool wsStarted;
  bool wsConnected;
  bool wsJustConnected = false;
  bool pendingEntryCmd = false;
  bool pendingEntryOpen = false;
  bool pendingExitCmd = false;
  bool pendingExitOpen = false;
  unsigned long lastWifiRetryMs;

  static ParkingNetwork* instance;

  void runConnectionProbe() {
    IPAddress resolvedIp;
    Serial.print("[WS-DBG] Resolving DNS: ");
    Serial.println(WS_HOST);
    if (WiFi.hostByName(WS_HOST, resolvedIp)) {
      Serial.print("[WS-DBG] DNS OK -> ");
      Serial.println(resolvedIp);
    } else {
      Serial.println("[WS-DBG] DNS GAGAL! Cek domain / internet.");
      return;
    }

#if WS_USE_SSL
    WiFiClientSecure probe;
    probe.setInsecure();
#else
    WiFiClient probe;
#endif
    probe.setTimeout(5000);

    Serial.print("[WS-DBG] Probe ");
    Serial.print(WS_USE_SSL ? "TLS" : "TCP");
    Serial.print(" ke ");
    Serial.print(WS_HOST);
    Serial.print(":");
    Serial.println(WS_PORT);

    if (!probe.connect(WS_HOST, WS_PORT)) {
#if WS_USE_SSL
      char errBuf[128] = {0};
      probe.lastError(errBuf, sizeof(errBuf));
      Serial.print("[WS-DBG] Probe GAGAL: ");
      Serial.println(errBuf[0] ? errBuf : "connect() return false (timeout/refused)");
#else
      Serial.println("[WS-DBG] Probe TCP GAGAL (timeout/refused)");
#endif
      probe.stop();
      return;
    }

    Serial.println("[WS-DBG] Socket/TLS tersambung! Mengirim uji HTTP WebSocket Upgrade...");
    probe.printf(
      "GET %s HTTP/1.1\r\n"
      "Host: %s\r\n"
      "Upgrade: websocket\r\n"
      "Connection: Upgrade\r\n"
      "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
      "Sec-WebSocket-Version: 13\r\n"
      "\r\n",
      WS_PATH,
      WS_HOST
    );

    unsigned long waitStart = millis();
    while (!probe.available() && millis() - waitStart < 4000) {
      delay(10);
    }

    if (!probe.available()) {
      Serial.println("[WS-DBG] Tidak ada respons HTTP dari server (timeout 4s)");
    } else {
      String statusLine = probe.readStringUntil('\n');
      statusLine.trim();
      Serial.print("[WS-DBG] HTTP Response: ");
      Serial.println(statusLine);
    }
    probe.stop();
  }

  void startWebSocket() {
    if (wsStarted) return;
    wsStarted = true;

#if WS_DEBUG
    runConnectionProbe();
#endif

#if WS_USE_SSL
    webSocket.beginSSL(WS_HOST, WS_PORT, WS_PATH);
    Serial.print("[WS] Menghubungkan ke wss://");
#else
    webSocket.begin(WS_HOST, WS_PORT, WS_PATH);
    Serial.print("[WS] Menghubungkan ke ws://");
#endif
    webSocket.onEvent(onWsEventStatic);
    webSocket.setReconnectInterval(5000);
    Serial.print(WS_HOST);
    Serial.print(":");
    Serial.print(WS_PORT);
    Serial.println(WS_PATH);
  }

  static void printPayload(uint8_t* payload, size_t length) {
    if (!payload || length == 0) return;
    for (size_t i = 0; i < length; i++) {
      Serial.print((char)payload[i]);
    }
  }

  void handleIncomingText(uint8_t* payload, size_t length) {
    if (!payload || length == 0) return;
    char msg[192];
    size_t copyLen = (length < sizeof(msg) - 1) ? length : (sizeof(msg) - 1);
    memcpy(msg, payload, copyLen);
    msg[copyLen] = '\0';

    if (strstr(msg, "\"gate_command\"") == nullptr) return;

    bool isOpen = (strstr(msg, "\"open\"") != nullptr);
    bool isClose = (strstr(msg, "\"close\"") != nullptr);
    if (!isOpen && !isClose) return;

    if (strstr(msg, "\"entry\"") != nullptr) {
      pendingEntryCmd = true;
      pendingEntryOpen = isOpen;
    } else if (strstr(msg, "\"exit\"") != nullptr) {
      pendingExitCmd = true;
      pendingExitOpen = isOpen;
    }
  }

  static void onWsEventStatic(WStype_t type, uint8_t* payload, size_t length) {
    if (!instance) return;
    switch (type) {
      case WStype_DISCONNECTED:
        Serial.print("[WS] Terputus / gagal konek");
        if (length > 0) {
          Serial.print(" (");
          printPayload(payload, length);
          Serial.print(")");
        }
        Serial.println();
        instance->wsConnected = false;
        break;

      case WStype_CONNECTED:
        instance->wsConnected = true;
        instance->wsJustConnected = true;
        Serial.print("[WS] Terhubung ke server! Path: ");
        printPayload(payload, length);
        Serial.println();
        break;

      case WStype_ERROR:
        Serial.print("[WS-ERR] ");
        printPayload(payload, length);
        Serial.println();
        break;

      case WStype_TEXT:
#if WS_DEBUG
        Serial.print("[WS-DBG] RX TEXT: ");
        printPayload(payload, length);
        Serial.println();
#endif
        instance->handleIncomingText(payload, length);
        break;

      case WStype_PING:
#if WS_DEBUG
        Serial.println("[WS-DBG] RX PING");
#endif
        break;

      case WStype_PONG:
#if WS_DEBUG
        Serial.println("[WS-DBG] RX PONG");
#endif
        break;

      default:
#if WS_DEBUG
        Serial.print("[WS-DBG] Event lain type=");
        Serial.println((int)type);
#endif
        break;
    }
  }
};

ParkingNetwork* ParkingNetwork::instance = nullptr;

#endif // NETWORK_H
