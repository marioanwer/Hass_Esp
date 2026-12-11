#include <Arduino.h>
#include "Config.h"
#include "Buttons.h"

#define DEBOUNCE_MS    30
#define LONG_PRESS_MS  1000   // hold this long = long press
#define CLICK_MAX_MS   500    // a press shorter than this = click

struct Button {
    int pin;
    bool stable;
    bool lastReading;
    unsigned long lastChange;
    unsigned long pressStart;
    bool longSent;
};

static Button nextBtn = {PIN_BTN_NEXT, HIGH, HIGH, 0, 0, false};
static Button prevBtn = {PIN_BTN_PREV, HIGH, HIGH, 0, 0, false};
static bool comboActive = false;

static void updateButton(Button &b) {
    bool reading = digitalRead(b.pin);
    unsigned long now = millis();

    if (reading != b.lastReading) {
        b.lastChange = now;
        b.lastReading = reading;
    }
    if (now - b.lastChange >= DEBOUNCE_MS) {
        b.stable = reading;
    }
}

void buttonsInit() {
    pinMode(PIN_BTN_NEXT, INPUT_PULLUP);
    pinMode(PIN_BTN_PREV, INPUT_PULLUP);
}

static unsigned long heldMs(const Button &b) {
    if (comboActive) return 0;
    if (b.stable != LOW || b.pressStart == 0) return 0;
    return millis() - b.pressStart;
}

unsigned long buttonsNextHeldMs() { return heldMs(nextBtn); }
unsigned long buttonsPrevHeldMs() { return heldMs(prevBtn); }

ButtonEvent buttonsUpdate() {
    updateButton(nextBtn);
    updateButton(prevBtn);
    unsigned long now = millis();

    bool nextDown = (nextBtn.stable == LOW);
    bool prevDown = (prevBtn.stable == LOW);

    // تسجيل بداية الضغط
    if (nextDown && nextBtn.pressStart == 0) { nextBtn.pressStart = now; nextBtn.longSent = false; }
    if (prevDown && prevBtn.pressStart == 0) { prevBtn.pressStart = now; prevBtn.longSent = false; }

    // الزرارين مع بعض
    if (nextDown && prevDown && !comboActive) {
        comboActive = true;
        return BOTH_BUTTONS_PRESS;
    }

    // لحد ما الاتنين يتسابوا، منرجّعش أي حدث
    if (comboActive) {
        if (!nextDown && !prevDown) {
            comboActive = false;
            nextBtn.pressStart = 0;
            prevBtn.pressStart = 0;
        }
        return NO_EVENT;
    }

    // ضغطة طويلة
    if (nextDown && !nextBtn.longSent && now - nextBtn.pressStart >= LONG_PRESS_MS) {
        nextBtn.longSent = true;
        return NEXT_LONG_PRESS;
    }
    if (prevDown && !prevBtn.longSent && now - prevBtn.pressStart >= LONG_PRESS_MS) {
        prevBtn.longSent = true;
        return PREV_LONG_PRESS;
    }

    // ضغطة قصيرة (بتتحسب لما نسيب الزرار، ولازم تكون أقل من CLICK_MAX_MS)
    if (!nextDown && nextBtn.pressStart != 0) {
        unsigned long held = now - nextBtn.pressStart;
        nextBtn.pressStart = 0;
        if (!nextBtn.longSent && held <= CLICK_MAX_MS) return NEXT_SHORT_PRESS;
    }
    if (!prevDown && prevBtn.pressStart != 0) {
        unsigned long held = now - prevBtn.pressStart;
        prevBtn.pressStart = 0;
        if (!prevBtn.longSent && held <= CLICK_MAX_MS) return PREV_SHORT_PRESS;
    }

    return NO_EVENT;
}