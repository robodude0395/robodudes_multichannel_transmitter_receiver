// Diagnostics screen: one text row per step, colour coded, plus a final verdict.
#pragma once
#include "report.h"

void uiSplash();                         // colour boxes + title, shown once at boot
void uiDraw(const Report& r);            // redraws every row (cheap, no flicker)
const char* uiVerdict(const Report& r, bool& good);
