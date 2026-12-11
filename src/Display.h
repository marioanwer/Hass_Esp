#ifndef DISPLAY_H
#define DISPLAY_H

void displayInit();
void displayUpdate();                       // must be called every loop (handles buttons internally)

// Device (0..3) whose page is open now, or -1 on the default screen.
int displayGetSelectedDevice();

#endif