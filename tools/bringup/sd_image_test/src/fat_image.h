// FatFs side: mount, scan the root directory, show the first valid BMP.
#pragma once
#include "report.h"

// Calls `progress` after each stage so the screen can update.
void fatShowFirstImage(Report& r, void (*progress)(const Report&));
const char* fresultText(int res);
