// Compact live "gamepad tester" screen for the active HID interface (160x128, one screen, no buttons).
#pragma once
#include <Arduino.h>
// Forget everything drawn: the next update clears the screen and redraws all widgets.
void hidViewReset();
// Draw what changed since last time, within a small time budget (never stalls USB for long).
void hidViewUpdate();
