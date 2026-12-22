// State shared between the USB host callbacks (writers) and the UI (reader).
// Everything runs in the main loop (tuh_task), so no locking is needed, except the two
// volatile flags set from the USB interrupt hook.
#pragma once
#include <stdint.h>
#include "hid_parser.h"
#include "hid_report.h"
#include "usb_classify.h"

enum UsbStage : uint8_t {
  STAGE_NO_DEVICE = 0,
  STAGE_ATTACHED,   // port connect seen
  STAGE_DEVDESC,    // device descriptor read
  STAGE_CFGDESC,    // configuration descriptor read
  STAGE_MOUNTED,    // address assigned and configuration set
};

enum UsbVerdict : uint8_t {
  V_NO_DEVICE = 0,
  V_ENUMERATING,
  V_ENUM_FAIL,     // see failStage
  V_NOT_HID,       // device enumerated, no HID interface (Xbox, hub, other)
  V_HID_OK,
  V_PARSE_FAIL,    // HID interface present, report descriptor unusable
};

static const int USB_STR_LEN = 24;
static const int USB_MAX_HID = 4;  // matches CFG_TUH_HID

struct HidSlot {
  bool active;
  bool tooBig;     // report descriptor larger than the enumeration buffer
  uint8_t itfProto;  // 0 none, 1 boot keyboard, 2 boot mouse
  HidParseResult parse;
  uint16_t descLen;
  uint8_t rawLen;
  uint8_t raw[8];  // first bytes of the last report (zero padded)
  uint8_t daddr;     // device address the slot belongs to (callbacks give daddr and idx)
  uint8_t armState;  // result of the last tuh_hid_receive_report: 0 never tried, 1 OK, 2 FAIL
  uint16_t lastLen;  // length in bytes of the last report callback
  uint32_t rxCount;  // report callbacks since mount (includes empty and undecodable ones)
  uint32_t armFails; // failed receive arm calls since mount
  uint32_t decFails; // reports the decoder rejected (unknown report ID)
  // Endpoint and protocol facts from the configuration descriptor (0 when unknown).
  uint8_t itfNum;
  uint8_t itfSub;       // bInterfaceSubClass (1 = boot)
  uint8_t epIn;         // interrupt IN endpoint address
  uint16_t epMps;
  uint8_t epInterval;   // bInterval in ms (low and full speed)
  // Receive arming.
  uint8_t recvRv;       // last tuh_hid_receive_report() return: 0 false, 1 true, 2 never called
  uint32_t armTries;    // tuh_hid_receive_report() calls since mount
  // SET_IDLE(0) sent by the test from the main loop (the TinyUSB driver already sends one before mount).
  uint8_t siState;      // 0 to do, 1 pending, 2 OK, 3 failed or stalled
  uint8_t siTries;
  // Interrupt versus polled GET_REPORT.
  bool intEver;         // an interrupt IN report arrived (latches INT mode)
  bool pollMode;        // fallback active: GET_REPORT over the control pipe
  uint32_t armMs;       // time of the first arm
  uint32_t nextPollMs;
  uint32_t pollOk, pollFail;
  uint8_t pollIdx;      // which report ID is requested next
  HidDesc desc;
  HidLive live;
};

struct UsbStatus {
  bool coreInit;
  uint8_t stage;      // UsbStage
  uint8_t verdict;    // UsbVerdict
  uint8_t failStage;  // stage reached when ENUM FAIL fired
  uint8_t addr;
  uint8_t speed;      // 0 full, 1 low, 2 high (TinyUSB tusb_speed_t)
  bool haveDev;
  uint16_t vid, pid;
  uint8_t devClass;
  bool haveCls;
  bool clsBad;        // configuration descriptor malformed
  UsbClassInfo cls;
  char mfr[USB_STR_LEN];
  char prod[USB_STR_LEN];
  uint32_t attachMs;
  uint32_t changeSeq;  // bumped on every state change so the UI knows to redraw the status screen
  HidSlot slots[USB_MAX_HID];
};

extern UsbStatus g_usb;
