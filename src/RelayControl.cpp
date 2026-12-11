#include <Arduino.h>
#include "Config.h"
#include "RelayControl.h"

static const uint8_t relayPins[RELAY_COUNT] = {
    PIN_RELAY_1, PIN_RELAY_2, PIN_RELAY_3, PIN_RELAY_4
};
static bool relayState[RELAY_COUNT] = {false, false, false, false};

// Converts logical state (on/off) to the pin level, based on relay polarity
static uint8_t levelFor(bool on) {
    bool high = RELAY_ACTIVE_LOW ? !on : on;
    return high ? HIGH : LOW;
}

void relayInit() {
    for (uint8_t i = 0; i < RELAY_COUNT; i++) {
        pinMode(relayPins[i], OUTPUT);
        digitalWrite(relayPins[i], levelFor(false));   // OFF from the first moment
        relayState[i] = false;
    }
}

void relaySet(uint8_t index, bool on) {
    if (index >= RELAY_COUNT) return;
    relayState[index] = on;
    digitalWrite(relayPins[index], levelFor(on));
}

void relayToggle(uint8_t index) {
    if (index >= RELAY_COUNT) return;
    relaySet(index, !relayState[index]);
}

void relayAllOff() {
    for (uint8_t i = 0; i < RELAY_COUNT; i++) relaySet(i, false);
}

bool relayIsOn(uint8_t index) {
    if (index >= RELAY_COUNT) return false;
    return relayState[index];
}