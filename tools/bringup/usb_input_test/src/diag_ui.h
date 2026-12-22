// Colour-coded status screen (everything before "HID OK") and the boot splash.
#pragma once
#include <Arduino.h>
void diagSplash();        // title and the "do not use the Black Pill USB-C" warning
void diagReset();         // force a full redraw of the status screen
void diagUpdate();        // redraw at most one changed text row per call (never stalls USB)
