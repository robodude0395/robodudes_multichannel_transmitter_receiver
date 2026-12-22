// USB configuration descriptor walk: interface class list and device verdict inputs.
// Hardware independent: no Arduino, no TinyUSB, no heap.
#pragma once
#include <stdint.h>

static const int USB_MAX_IFACES = 8;

struct UsbIface {
  uint8_t number;
  uint8_t cls, sub, proto;
  uint8_t epIn;        // first interrupt IN endpoint address (with bit 7), 0 when none
  uint16_t epMps;      // its wMaxPacketSize
  uint8_t epInterval;  // its bInterval (ms for low and full speed)
};

struct UsbClassInfo {
  UsbIface ifs[USB_MAX_IFACES];
  uint8_t n;
  bool truncated;  // more interfaces than USB_MAX_IFACES
  uint8_t nHid;
  bool xbox360;    // vendor 0xFF, subclass 0x5D, protocol 0x01
  bool xboxOne;    // vendor 0xFF, subclass 0x47
  bool hub;        // class 0x09
};

// Walk a configuration descriptor (alternate setting 0 interfaces only).
// Returns false when the descriptor is malformed (bad length or cut off).
bool usbClassify(const uint8_t* cfg, uint16_t len, UsbClassInfo& out);

// Class name for display: HID, HUB, AUDIO, MSC, CDC, VEND, or "xx" hex in buf (>= 4 bytes).
const char* usbClassName(uint8_t cls, char* buf);
