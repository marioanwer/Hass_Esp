#ifndef WEBPANEL_H
#define WEBPANEL_H

#include <stdint.h>

void webPanelInit();     // call once in setup (after wifiInit)
void webPanelUpdate();   // call every loop (non-blocking)

// Returns true ONCE when a relay was changed from the web page.
// index = relay number (0..3), on = new state.
bool webPanelGetRelayEvent(uint8_t &index, bool &on);

#endif