#ifndef BUTTONS_H
#define BUTTONS_H

enum ButtonEvent {
    NO_EVENT,
    NEXT_SHORT_PRESS,
    PREV_SHORT_PRESS,
    NEXT_LONG_PRESS,
    PREV_LONG_PRESS,
    BOTH_BUTTONS_PRESS
};

void buttonsInit();
ButtonEvent buttonsUpdate();

// How long (ms) the button has been held right now. 0 = not held
// (also 0 while both buttons are pressed together).
unsigned long buttonsNextHeldMs();
unsigned long buttonsPrevHeldMs();

#endif