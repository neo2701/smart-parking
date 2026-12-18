#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include "config.h"

struct SlotInfo {
  uint8_t id;
  uint8_t trigPin;
  uint8_t echoPin;
  bool occupied;
  bool candidateOccupied;
  unsigned long candidateSinceMs;
  long lastDistanceCm;
  uint8_t errorCount;
  bool sensorError;
};

class ParkingSensors {
public:
  void init() {
    const uint8_t trigPins[TOTAL_SLOTS] = { TRIG_1, TRIG_2, TRIG_3 };
    const uint8_t echoPins[TOTAL_SLOTS] = { ECHO_1, ECHO_2, ECHO_3 };

    for (uint8_t i = 0; i < TOTAL_SLOTS; i++) {
      slots[i].id = i + 1;
      slots[i].trigPin = trigPins[i];
      slots[i].echoPin = echoPins[i];
      slots[i].occupied = false;
      slots[i].candidateOccupied = false;
      slots[i].candidateSinceMs = 0;
      slots[i].lastDistanceCm = -1;
      slots[i].errorCount = 0;
      slots[i].sensorError = false;

      pinMode(slots[i].trigPin, OUTPUT);
      digitalWrite(slots[i].trigPin, LOW);
      pinMode(slots[i].echoPin, INPUT);
    }

    pinMode(IR_1_PIN, INPUT);
    pinMode(IR_2_PIN, INPUT);

    lastUsReadMs = 0;
    currentSlotIndex = 0;
    entryIrBlocked = false;
    exitIrBlocked = false;
    slotChangedFlag = false;
  }

  // Dipanggil setiap iterasi loop() secara non-blocking
  void update(unsigned long now) {
    // 1. Baca kedua sensor IR (Active LOW pada modul LM393)
    entryIrBlocked = (digitalRead(IR_1_PIN) == LOW);
    exitIrBlocked = (digitalRead(IR_2_PIN) == LOW);

    // 2. Baca 1 sensor ultrasonik secara bergiliran setiap US_STAGGER_MS
    if (now - lastUsReadMs >= US_STAGGER_MS) {
      lastUsReadMs = now;
      readAndUpdateSlot(currentSlotIndex, now);
      currentSlotIndex = (currentSlotIndex + 1) % TOTAL_SLOTS;
    }
  }

  bool consumeSlotChanged() {
    bool changed = slotChangedFlag;
    slotChangedFlag = false;
    return changed;
  }

  int getOccupiedCount() const {
    int count = 0;
    for (uint8_t i = 0; i < TOTAL_SLOTS; i++) {
      if (slots[i].occupied) count++;
    }
    return count;
  }

  int getAvailableCount() const {
    return TOTAL_SLOTS - getOccupiedCount();
  }

  const SlotInfo& getSlot(uint8_t index) const {
    return slots[index];
  }

  bool isEntryIrBlocked() const {
    return entryIrBlocked;
  }

  bool isExitIrBlocked() const {
    return exitIrBlocked;
  }

private:
  SlotInfo slots[TOTAL_SLOTS];
  unsigned long lastUsReadMs;
  uint8_t currentSlotIndex;
  bool entryIrBlocked;
  bool exitIrBlocked;
  bool slotChangedFlag;

  long readUltrasonicCM(uint8_t trigPin, uint8_t echoPin) {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);

    long duration = pulseIn(echoPin, HIGH, ULTRASONIC_TIMEOUT_US);
    if (duration == 0) return -1;
    return (long)(duration * 0.034f / 2.0f);
  }

  void readAndUpdateSlot(uint8_t index, unsigned long now) {
    SlotInfo& slot = slots[index];
    long dist = readUltrasonicCM(slot.trigPin, slot.echoPin);

    if (dist < 0) {
      if (slot.errorCount < 255) slot.errorCount++;
      if (slot.errorCount >= SENSOR_MAX_ERR_COUNT && !slot.sensorError) {
        slot.sensorError = true;
        slot.lastDistanceCm = -1;
        slotChangedFlag = true;
      }
      return;
    }

    // Pembacaan valid
    slot.errorCount = 0;
    if (slot.sensorError) {
      slot.sensorError = false;
      slotChangedFlag = true;
    }
    slot.lastDistanceCm = dist;

    bool detectedOccupied = (dist >= SLOT_MIN_DISTANCE_CM && dist <= SLOT_MAX_DISTANCE_CM);

    if (detectedOccupied != slot.occupied) {
      if (detectedOccupied != slot.candidateOccupied) {
        slot.candidateOccupied = detectedOccupied;
        slot.candidateSinceMs = now;
      } else if (now - slot.candidateSinceMs >= SLOT_DEBOUNCE_MS) {
        slot.occupied = detectedOccupied;
        slotChangedFlag = true;
      }
    } else {
      slot.candidateOccupied = slot.occupied;
      slot.candidateSinceMs = now;
    }
  }
};

#endif // SENSORS_H
