#include "usb_classify.h"
#include <stdio.h>
#include <string.h>

bool usbClassify(const uint8_t* cfg, uint16_t len, UsbClassInfo& out) {
  memset(&out, 0, sizeof out);
  if (len < 4 || cfg[1] != 0x02) return false;
  uint16_t total = (uint16_t)(cfg[2] | (cfg[3] << 8));
  if (total < len) len = total;
  uint16_t pos = 0;
  int cur = -1;  // index of the alternate 0 interface the walk is inside, -1 when none
  while (pos < len) {
    const uint8_t dl = cfg[pos];
    if (dl < 2 || pos + dl > len) return false;
    if (cfg[pos + 1] == 0x04 && dl >= 9) cur = -1;  // any new interface ends the previous one
    if (cfg[pos + 1] == 0x05 && dl >= 7 && cur >= 0 && out.ifs[cur].epIn == 0 && (cfg[pos + 2] & 0x80) &&
        (cfg[pos + 3] & 0x03) == 0x03) {  // endpoint: first interrupt IN of the current interface
      out.ifs[cur].epIn = cfg[pos + 2];
      out.ifs[cur].epMps = (uint16_t)(cfg[pos + 4] | (cfg[pos + 5] << 8));
      out.ifs[cur].epInterval = cfg[pos + 6];
    }
    if (cfg[pos + 1] == 0x04 && dl >= 9 && cfg[pos + 3] == 0) {  // interface, alternate 0
      const uint8_t cls = cfg[pos + 5], sub = cfg[pos + 6], proto = cfg[pos + 7];
      if (out.n < USB_MAX_IFACES) {
        UsbIface& i = out.ifs[out.n++];
        i.number = cfg[pos + 2];
        i.cls = cls;
        i.sub = sub;
        i.proto = proto;
        cur = out.n - 1;
      } else {
        out.truncated = true;
      }
      if (cls == 0x03) out.nHid++;
      if (cls == 0x09) out.hub = true;
      if (cls == 0xFF && sub == 0x5D && proto == 0x01) out.xbox360 = true;
      if (cls == 0xFF && sub == 0x47) out.xboxOne = true;
    }
    pos = (uint16_t)(pos + dl);
  }
  return true;
}

const char* usbClassName(uint8_t cls, char* buf) {
  switch (cls) {
    case 0x01: return "AUDIO";
    case 0x02: return "CDC";
    case 0x03: return "HID";
    case 0x08: return "MSC";
    case 0x09: return "HUB";
    case 0x0A: return "CDCD";
    case 0xE0: return "WLESS";
    case 0xFF: return "VEND";
    default: snprintf(buf, 4, "%02X", (unsigned)cls); return buf;
  }
}
