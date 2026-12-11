#include <Arduino.h>
#include "DHT.h"
#include "Config.h"
#include "DHTSensor.h"

#define DHT_TYPE         DHT22
#define DHT_INTERVAL_MS  2000   // الحساس محتاج 2 ثانية على الأقل بين كل قراءة

static DHT dht(PIN_DHT, DHT_TYPE);

static float temperature = 0;
static float humidity = 0;
static bool valid = false;
static unsigned long lastRead = 0;

void dhtInit() {
    dht.begin();
}

void dhtUpdate() {
    if (millis() - lastRead < DHT_INTERVAL_MS) return;
    lastRead = millis();

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (isnan(h) || isnan(t)) {
        // القراءة فشلت: منغيّرش آخر قيمة سليمة
        Serial.println("DHT READ FAILED");
        return;
    }

    humidity = h;
    temperature = t;
    valid = true;
}

float getTemperature() { return temperature; }
float getHumidity()    { return humidity; }
bool  dhtIsValid()     { return valid; }