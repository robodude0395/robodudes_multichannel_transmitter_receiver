// TinyUSB configuration: host only, OTG FS core, bare-metal (no RTOS), full speed.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define CFG_TUSB_MCU OPT_MCU_STM32F4
#define CFG_TUSB_OS OPT_OS_NONE
#define CFG_TUSB_DEBUG 0
#define CFG_TUSB_RHPORT0_MODE (OPT_MODE_HOST | OPT_MODE_FULL_SPEED)
#define CFG_TUH_ENUMERATION_BUFSIZE 1024  // config and HID report descriptors must each fit
#define CFG_TUH_HUB 0                     // hubs are not supported by this test
#define CFG_TUH_DEVICE_MAX 1
#define CFG_TUH_ENDPOINT_MAX 8
#define CFG_TUH_HID 4  // up to 4 HID interfaces
#define CFG_TUH_HID_EPIN_BUFSIZE 64
#define CFG_TUH_HID_EPOUT_BUFSIZE 64
#ifdef __cplusplus
}
#endif
