#include <Arduino.h>
#include <math.h>
#include "Config.h"
#include "ACS712.h"

static const uint8_t acsPins[ACS_COUNT] = {
    PIN_ACS_1, PIN_ACS_2, PIN_ACS_3, PIN_ACS_4
};

static const uint32_t WINDOW_MS = 100;    // 5 دورات من 50Hz
static const uint32_t CALIB_WINDOWS = 10; // ~4 ثواني معايرة (10 لفّات × 4 قنوات × 100ms)

static float current[ACS_COUNT]  = {0, 0, 0, 0};
static float offsetMv[ACS_COUNT] = {0, 0, 0, 0};

// حالة القياس الحالي
static uint8_t  channel = 0;
static uint32_t windowStart = 0;
static double   sum = 0, sumSq = 0;
static uint32_t n = 0;

// حالة المعايرة
static bool     ready = false;
static uint32_t calibCount = 0;
static double   calibSum[ACS_COUNT] = {0, 0, 0, 0};

static void resetWindow() {
    sum = 0; sumSq = 0; n = 0;
    windowStart = millis();
}

void acsInit() {
    analogReadResolution(12);
    for (uint8_t i = 0; i < ACS_COUNT; i++) {
        analogSetPinAttenuation(acsPins[i], ADC_11db);
    }
    channel = 0;
    ready = false;
    calibCount = 0;
    resetWindow();
}

void acsUpdate() {
    // بناخد كام عينة في كل نداء من غير ما نعطّل الـ loop
    for (uint8_t k = 0; k < 8; k++) {
        float mv = analogReadMilliVolts(acsPins[channel]);
        sum += mv;
        sumSq += (double)mv * mv;
        n++;
    }

    if (millis() - windowStart < WINDOW_MS) return;

    // خلصت نافذة القياس للقناة دي
    double mean = sum / n;
    double variance = sumSq / n - mean * mean;
    if (variance < 0) variance = 0;
    // ADC reads voltage AFTER divider. To get ACS712 voltage: divide by divider ratio.
    // Vrms_ACS712 = Vrms_ADC / ACS_DIVIDER_RATIO
    double vrmsMv = sqrt(variance) / ACS_DIVIDER_RATIO;

    if (!ready) {
        calibSum[channel] += mean;   // المعايرة: نجمع المتوسط (جهد ADC عند صفر تيار)
    } else {
        // I = Vrms_ACS712 / Sensitivity = Vrms_ADC / (Divider_Ratio * Sensitivity)
        float irms = vrmsMv / ACS_SENSITIVITY_MV_A;
        if (irms < ACS_NOISE_FLOOR_A) irms = 0;
        current[channel] = irms;
    }

    // القناة اللي بعدها
    channel++;
    if (channel >= ACS_COUNT) {
        channel = 0;
        if (!ready) {
            calibCount++;
            if (calibCount >= CALIB_WINDOWS) {
                for (uint8_t i = 0; i < ACS_COUNT; i++) {
                    offsetMv[i] = calibSum[i] / calibCount;
                }
                ready = true;
            }
        }
    }
    resetWindow();
}

float acsGetCurrent(uint8_t ch) {
    if (ch >= ACS_COUNT) return 0;
    return current[ch];
}

float acsGetOffsetMv(uint8_t ch) {
    if (ch >= ACS_COUNT) return 0;
    return offsetMv[ch];
}

bool acsIsReady() { return ready; }