#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include "WiFiManager.h"

static Preferences prefs;
static bool apActive = false;
static bool staConnected = false;
static bool provisioningMode = true;
static String apSSID = "HASS-TEST";
static String apPass = "12345678";
static String deviceId = "HASS";

void generateDeviceId() {
    uint64_t chipId = ESP.getEfuseMac();
    char buf[16];
    snprintf(buf, sizeof(buf), "HASS-%04X%04X", (uint16_t)(chipId >> 32), (uint16_t)chipId);
    deviceId = String(buf);
}

void loadCredentials(String &ssid, String &pass) {
    prefs.begin("wifi", true);
    ssid = prefs.getString("ssid", "");
    pass = prefs.getString("pass", "");
    prefs.end();
}

void saveCredentials(const String &ssid, const String &pass) {
    prefs.begin("wifi", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.end();
}

void clearCredentials() {
    prefs.begin("wifi", false);
    prefs.remove("ssid");
    prefs.remove("pass");
    prefs.end();
}

void startAPMode() {
    generateDeviceId();
    apSSID = deviceId;
    WiFi.mode(WIFI_AP_STA);
    apActive = WiFi.softAP(apSSID.c_str(), apPass.c_str());
    if (apActive) {
        Serial.print("AP started: ");
        Serial.println(apSSID);
        Serial.print("AP IP: ");
        Serial.println(WiFi.softAPIP());
    } else {
        Serial.println("AP FAILED to start");
    }
    provisioningMode = true;
}

void tryConnectSTA(const String &ssid, const String &pass) {
    Serial.printf("Connecting to STA: %s\n", ssid.c_str());
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
    // Don't block here - wifiUpdate() will check status and update staConnected
    provisioningMode = true;  // Stay in provisioning mode until connected
}

void wifiInit() {
    startAPMode();

    // Try to load saved credentials and connect
    String ssid, pass;
    loadCredentials(ssid, pass);
    if (ssid.length() > 0) {
        Serial.println("Found saved credentials, attempting STA connection...");
        tryConnectSTA(ssid, pass);
    }
}

void wifiUpdate() {
    static uint32_t lastReconnect = 0;

    // Always check WiFi status - this handles both initial connection and reconnection
    if (!staConnected) {
        // If we're in the middle of connecting (WiFi.begin was called), check status
        if (WiFi.status() == WL_CONNECTED) {
            staConnected = true;
            provisioningMode = false;
            Serial.println();
            Serial.print("STA Connected! IP: ");
            Serial.println(WiFi.localIP());
        }
        // If not connected and not currently trying, try reconnect every 30 seconds
        else if (!provisioningMode) {
            if (millis() - lastReconnect >= 30000) {
                lastReconnect = millis();
                String ssid, pass;
                loadCredentials(ssid, pass);
                if (ssid.length() > 0) {
                    tryConnectSTA(ssid, pass);
                }
            }
        }
    }

    // Check if STA got disconnected
    if (staConnected && WiFi.status() != WL_CONNECTED) {
        staConnected = false;
        Serial.println("STA disconnected, switching to AP mode");
        WiFi.mode(WIFI_AP);
    }
}

bool wifiIsApActive() {
    return apActive;
}

bool wifiIsStaConnected() {
    return staConnected;
}

bool wifiIsProvisioningMode() {
    return provisioningMode;
}

String wifiGetApSSID() {
    return apSSID;
}

String wifiGetStaIP() {
    return staConnected ? WiFi.localIP().toString() : "";
}

String wifiGetApIP() {
    return apActive ? WiFi.softAPIP().toString() : "";
}

String wifiGetDeviceId() {
    return deviceId;
}