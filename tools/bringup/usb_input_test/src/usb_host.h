// TinyUSB host glue for the OTG FS core: clocks, pins, forced host mode, callbacks.
#pragma once
#include "usb_status.h"
void usbHostInit();  // call once, after lcdBegin
void usbHostPoll();  // call every loop(): tuh_task, string requests, enumeration watchdog
const char* usbStageText(uint8_t stage);
const char* usbSpeedText(uint8_t speed);
