#ifndef GATES_H
#define GATES_H

#include <Arduino.h>
#include <ESP32Servo.h>
#include "config.h"

enum GateState {
  GATE_CLOSED,
  GATE_OPEN,
  GATE_CLOSING_WAIT
};

class GateController {
public:
  void init() {
    servoIn.setPeriodHertz(50);
    servoExit.setPeriodHertz(50);
    servoIn.attach(SERVO_IN_PIN, 500, 2400);
    servoExit.attach(SERVO_EXIT_PIN, 500, 2400);

    servoIn.write(GATE_CLOSED_ANGLE);
    servoExit.write(GATE_CLOSED_ANGLE);

    entryState = GATE_CLOSED;
    exitState = GATE_CLOSED;
    entryOpenedAt = 0;
    entryClearSince = 0;
    exitOpenedAt = 0;
    exitClearSince = 0;

    fullDenied = false;
    lastFullDenyEventMs = 0;
    stateChanged = false;
    pendingEvent = "";
  }

  void update(unsigned long now, bool entryIrBlocked, bool exitIrBlocked, int availableSlots) {
    updateEntryGate(now, entryIrBlocked, availableSlots);
    updateExitGate(now, exitIrBlocked);
  }

  bool isEntryOpen() const {
    return entryState != GATE_CLOSED;
  }

  bool isExitOpen() const {
    return exitState != GATE_CLOSED;
  }

  bool isFullDenied() const {
    return fullDenied;
  }

  bool consumeStateChanged() {
    bool changed = stateChanged;
    stateChanged = false;
    return changed;
  }

  const char* consumeEvent() {
    const char* evt = pendingEvent;
    pendingEvent = "";
    return evt;
  }

private:
  Servo servoIn;
  Servo servoExit;

  GateState entryState;
  GateState exitState;

  unsigned long entryOpenedAt;
  unsigned long entryClearSince;
  unsigned long exitOpenedAt;
  unsigned long exitClearSince;

  bool fullDenied;
  unsigned long lastFullDenyEventMs;
  bool stateChanged;
  const char* pendingEvent;

  void updateEntryGate(unsigned long now, bool irBlocked, int availableSlots) {
    switch (entryState) {
      case GATE_CLOSED:
        if (irBlocked) {
          if (availableSlots > 0) {
            servoIn.write(GATE_OPEN_ANGLE);
            entryState = GATE_OPEN;
            entryOpenedAt = now;
            if (fullDenied) fullDenied = false;
            stateChanged = true;
            pendingEvent = "ENTRY_OPENED";
          } else {
            if (!fullDenied) {
              fullDenied = true;
              stateChanged = true;
            }
            if (lastFullDenyEventMs == 0 || (now - lastFullDenyEventMs >= FULL_DENY_COOLDOWN_MS)) {
              lastFullDenyEventMs = now;
              pendingEvent = "ENTRY_DENIED_FULL";
              stateChanged = true;
            }
          }
        } else {
          if (fullDenied) {
            fullDenied = false;
            stateChanged = true;
          }
        }
        break;

      case GATE_OPEN:
        if (!irBlocked && (now - entryOpenedAt >= GATE_MIN_OPEN_MS)) {
          entryState = GATE_CLOSING_WAIT;
          entryClearSince = now;
        }
        break;

      case GATE_CLOSING_WAIT:
        if (irBlocked) {
          // Kendaraan masih di sensor / kendaraan baru menyusul
          entryState = GATE_OPEN;
        } else if (now - entryClearSince >= GATE_CLOSE_DELAY_MS) {
          servoIn.write(GATE_CLOSED_ANGLE);
          entryState = GATE_CLOSED;
          stateChanged = true;
          pendingEvent = "ENTRY_CLOSED";
        }
        break;
    }
  }

  void updateExitGate(unsigned long now, bool irBlocked) {
    switch (exitState) {
      case GATE_CLOSED:
        if (irBlocked) {
          servoExit.write(GATE_OPEN_ANGLE);
          exitState = GATE_OPEN;
          exitOpenedAt = now;
          stateChanged = true;
          pendingEvent = "EXIT_OPENED";
        }
        break;

      case GATE_OPEN:
        if (!irBlocked && (now - exitOpenedAt >= GATE_MIN_OPEN_MS)) {
          exitState = GATE_CLOSING_WAIT;
          exitClearSince = now;
        }
        break;

      case GATE_CLOSING_WAIT:
        if (irBlocked) {
          exitState = GATE_OPEN;
        } else if (now - exitClearSince >= GATE_CLOSE_DELAY_MS) {
          servoExit.write(GATE_CLOSED_ANGLE);
          exitState = GATE_CLOSED;
          stateChanged = true;
          pendingEvent = "EXIT_CLOSED";
        }
        break;
    }
  }
};

#endif // GATES_H
