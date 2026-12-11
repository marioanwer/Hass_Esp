#ifndef WIFIMANAGER_H
#define WIFIMANAGER_H

#include <Arduino.h>

void wifiInit();           // call once in setup
void wifiUpdate();         // call in loop

bool wifiIsApActive();     // true if the AP is running
bool wifiIsStaConnected(); // true if connected to router
bool wifiIsProvisioningMode(); // true if in provisioning mode (AP only)

String wifiGetApSSID();    // AP SSID
String wifiGetApIP();      // AP IP address
String wifiGetStaIP();     // STA IP address (empty if not connected)
String wifiGetDeviceId();  // Device ID (based on MAC)

// WiFi credentials management
void saveCredentials(const String &ssid, const String &pass);
void clearCredentials();

#endif