#include "Config.h"
#include "Buzzer.h"
#include "DHTSensor.h"
#include "Display.h"
#include "RelayControl.h"
#include "ACS712.h"
#include "WiFiManager.h"
#include "WebPanel.h"

unsigned long lastPrint = 0;

void setup() {
    Serial.begin(115200);

    relayInit();   // أول حاجة: كل الريلاي OFF من أول لحظة

    buzzerInit();
    dhtInit();
    acsInit();
    displayInit();  // now initializes buttons internally
    wifiInit();
    webPanelInit();

    Serial.println("HASS SYSTEM STARTED");
    beepStartup();
}

void loop() {
    buzzerUpdate();
    dhtUpdate();
    acsUpdate();
    displayUpdate();  // handles all button logic internally now
    webPanelUpdate();
    wifiUpdate();

    // relay changed from the web page -> buzzer tone + Serial log
    uint8_t relayIdx;
    bool relayOn;
    if (webPanelGetRelayEvent(relayIdx, relayOn)) {
        Serial.printf("Relay %d -> %s (web)\n", relayIdx + 1, relayOn ? "ON" : "OFF");
        if (relayOn) beepRelayOn();
        else         beepRelayOff();
    }

    // temporary print every 5 s
    if (millis() - lastPrint >= 5000) {
        lastPrint = millis();
        if (dhtIsValid()) {
            Serial.print("Temp: ");
            Serial.print(getTemperature());
            Serial.print(" C   Humidity: ");
            Serial.print(getHumidity());
            Serial.println(" %");
        }
        if (acsIsReady()) {
            for (uint8_t i = 0; i < ACS_COUNT; i++) {
                Serial.print("K"); Serial.print(i + 1);
                Serial.print(": "); Serial.print(acsGetCurrent(i), 2);
                Serial.print(" A (zero "); Serial.print(acsGetOffsetMv(i), 0);
                Serial.println(" mV)");
            }
        }
    }
}