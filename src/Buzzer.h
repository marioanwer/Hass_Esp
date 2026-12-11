#ifndef BUZZER_H
#define BUZZER_H

void buzzerInit();
void buzzerUpdate();   // لازم تتنادي في كل loop

void beepStartup();
void beepButton();
void beepLongPress();
void beepBothButtons();
void beepRelayOn();
void beepRelayOff();
void beepWifiConnected();
void beepError();
void beepWarning();

#endif