#ifndef RELAYCONTROL_H
#define RELAYCONTROL_H

#include <stdint.h>

void relayInit();                        // call once in setup
void relaySet(uint8_t index, bool on);   // index 0..3
void relayToggle(uint8_t index);
void relayAllOff();
bool relayIsOn(uint8_t index);

#endif