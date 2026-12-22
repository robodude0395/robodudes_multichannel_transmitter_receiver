#include "usb_host.h"
#include <string.h>
#include "pins.h"
#include "stm32f4xx_hal.h"
#include "tusb.h"
// HCD_EVENT_DEVICE_ATTACH / REMOVE for the event hook. The vendored header trips -Wextra in C++.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "host/hcd.h"
#pragma GCC diagnostic pop

UsbStatus g_usb;

namespace {

volatile bool g_attachEvent = false;
volatile bool g_removeEvent = false;
uint16_t g_strBuf[USB_STR_LEN + 2];  // string descriptor: header word then UTF-16
// 0 idle, 1 manufacturer pending, 2 manufacturer done, 3 product pending, 4 all done
uint8_t g_strState = 0;
uint8_t g_strTries = 0;
uint32_t g_strNextMs = 0;
uint8_t g_strAddr = 0;

void bump() { g_usb.changeSeq++; }

void resetDevice() {
  const bool core = g_usb.coreInit;
  const uint32_t seq = g_usb.changeSeq;
  memset(&g_usb, 0, sizeof g_usb);
  g_usb.coreInit = core;
  g_usb.changeSeq = seq + 1;
  g_usb.verdict = V_NO_DEVICE;
  strcpy(g_usb.mfr, "n/a");
  strcpy(g_usb.prod, "n/a");
  g_strState = 0;
  g_strTries = 0;
  g_strNextMs = 0;
}

void utf16ToAscii(const uint16_t* buf, char* out) {
  const int bytes = buf[0] & 0xFF;
  int n = (bytes - 2) / 2;
  if (n > USB_STR_LEN - 1) n = USB_STR_LEN - 1;
  int o = 0;
  for (int i = 0; i < n; i++) {
    const uint16_t c = buf[1 + i];
    out[o++] = (c >= 0x20 && c < 0x7F) ? (char)c : '?';
  }
  out[o] = 0;
  if (o == 0) strcpy(out, "n/a");
}

void stringDone(tuh_xfer_t* xfer) {
  const bool ok = xfer->result == XFER_RESULT_SUCCESS;
  if (g_strState == 1) {
    if (ok) utf16ToAscii(g_strBuf, g_usb.mfr);
    g_strState = 2;
  } else if (g_strState == 3) {
    if (ok) utf16ToAscii(g_strBuf, g_usb.prod);
    g_strState = 4;
  }
  bump();
}

void updateVerdictAtMount() {
  int hidActive = 0, parseOk = 0;
  for (int i = 0; i < USB_MAX_HID; i++) {
    if (!g_usb.slots[i].active) continue;
    hidActive++;
    if (g_usb.slots[i].parse == HP_OK) parseOk++;
  }
  if (hidActive > 0) {
    g_usb.verdict = parseOk > 0 ? V_HID_OK : V_PARSE_FAIL;
  } else if (g_usb.haveCls && g_usb.cls.nHid > 0) {
    g_usb.verdict = V_ENUM_FAIL;  // HID interface present but the HID driver did not mount it
    g_usb.failStage = STAGE_MOUNTED;
  } else {
    g_usb.verdict = V_NOT_HID;
  }
}

void clockAndPins() {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_USB_OTG_FS_CLK_ENABLE();
  GPIO_InitTypeDef gi;
  memset(&gi, 0, sizeof gi);
  gi.Pin = GPIO_PIN_11 | GPIO_PIN_12;  // PIN_USB_DM, PIN_USB_DP
  gi.Mode = GPIO_MODE_AF_PP;
  gi.Pull = GPIO_NOPULL;
  gi.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gi.Alternate = GPIO_AF10_OTG_FS;
  HAL_GPIO_Init(GPIOA, &gi);
}

// No VBUS sensing and no ID pin: PA9 and PA10 stay free. Same bits the ST HAL clears or sets
// when vbus_sensing_enable is 0 [verify RM0383 GCCFG].
void noVbusSensing() {
  USB_OTG_FS->GCCFG |= USB_OTG_GCCFG_NOVBUSSENS;
  USB_OTG_FS->GCCFG &= ~(USB_OTG_GCCFG_VBUSASEN | USB_OTG_GCCFG_VBUSBSEN);
}

// Request the next report on a slot's interrupt IN endpoint and record the result.
void armReceive(HidSlot& s) {
  const uint8_t idx = (uint8_t)(&s - g_usb.slots);
  if (tuh_hid_receive_report(s.daddr, idx)) {
    s.armState = 1;
  } else {
    s.armState = 2;
    s.armFails++;
  }
}
}  // namespace

extern "C" {

uint32_t tusb_time_millis_api(void) { return millis(); }

void OTG_FS_IRQHandler(void) { tuh_int_handler(0, true); }

// Called from the interrupt: flags only.
void tuh_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr) {
  (void)rhport;
  (void)in_isr;
  if (eventid == HCD_EVENT_DEVICE_ATTACH) g_attachEvent = true;
  if (eventid == HCD_EVENT_DEVICE_REMOVE) g_removeEvent = true;
}

void tuh_enum_descriptor_device_cb(uint8_t daddr, const tusb_desc_device_t* d) {
  (void)daddr;
  g_usb.vid = d->idVendor;
  g_usb.pid = d->idProduct;
  g_usb.devClass = d->bDeviceClass;
  g_usb.haveDev = true;
  if (g_usb.stage < STAGE_DEVDESC) g_usb.stage = STAGE_DEVDESC;
  bump();
}

bool tuh_enum_descriptor_configuration_cb(uint8_t daddr, uint8_t cfg_index,
                                          const tusb_desc_configuration_t* cfg) {
  (void)daddr;
  (void)cfg_index;
  const uint16_t total = tu_le16toh(cfg->wTotalLength);
  const uint16_t len = total > CFG_TUH_ENUMERATION_BUFSIZE ? CFG_TUH_ENUMERATION_BUFSIZE : total;
  g_usb.haveCls = true;
  g_usb.clsBad = !usbClassify((const uint8_t*)cfg, len, g_usb.cls);
  if (g_usb.stage < STAGE_CFGDESC) g_usb.stage = STAGE_CFGDESC;
  bump();
  return true;
}

void tuh_mount_cb(uint8_t daddr) {
  g_usb.addr = daddr;
  g_usb.speed = (uint8_t)tuh_speed_get(daddr);
  g_usb.stage = STAGE_MOUNTED;
  updateVerdictAtMount();
  g_strState = 0;
  g_strAddr = daddr;
  bump();
}

void tuh_umount_cb(uint8_t daddr) {
  (void)daddr;
  resetDevice();
}

void tuh_hid_mount_cb(uint8_t daddr, uint8_t idx, uint8_t const* desc, uint16_t len) {
  if (idx >= USB_MAX_HID) return;
  HidSlot& s = g_usb.slots[idx];
  memset(&s, 0, sizeof s);
  s.active = true;
  s.daddr = daddr;
  s.itfProto = tuh_hid_interface_protocol(daddr, idx);
  s.descLen = len;
  if (desc == NULL || len == 0) {
    s.tooBig = true;
    s.parse = HP_ERR_TOO_BIG;
  } else {
    s.parse = hidParse(desc, len, s.desc);
  }
  hidLiveClear(s.live);
  armReceive(s);
  // tuh_mount_cb may have run before this callback: recompute the verdict so the order of the
  // two callbacks does not matter.
  if (g_usb.stage == STAGE_MOUNTED) updateVerdictAtMount();
  bump();
}
void tuh_hid_umount_cb(uint8_t daddr, uint8_t idx) {
  (void)daddr;
  if (idx < USB_MAX_HID) memset(&g_usb.slots[idx], 0, sizeof g_usb.slots[idx]);
  bump();
}
void tuh_hid_report_received_cb(uint8_t daddr, uint8_t idx, uint8_t const* report, uint16_t len) {
  if (idx < USB_MAX_HID && g_usb.slots[idx].active && g_usb.slots[idx].daddr == daddr) {
    HidSlot& s = g_usb.slots[idx];
    s.rxCount++;
    s.lastLen = len;
    s.rawLen = len > sizeof s.raw ? (uint8_t)sizeof s.raw : (uint8_t)len;
    memset(s.raw, 0, sizeof s.raw);
    memcpy(s.raw, report, s.rawLen);
    if (s.parse == HP_OK) {
      if (!hidDecode(s.desc, s.live, report, len)) s.decFails++;
    } else {
      s.live.reports++;
    }
    armReceive(s);  // TinyUSB 0.19 needs a new request after every report
  } else {
    tuh_hid_receive_report(daddr, idx);
  }
}
}  // extern "C"

void usbHostInit() {
  resetDevice();
  clockAndPins();
  noVbusSensing();
  tuh_hid_set_default_protocol(HID_PROTOCOL_REPORT);  // full report descriptors, also for keyboards
  g_usb.coreInit = tuh_init(0);
  noVbusSensing();  // again: the core reset inside tuh_init may have restored the defaults
  NVIC_SetPriority(OTG_FS_IRQn, 3);
  bump();
}

void usbHostPoll() {
  tuh_task();

  if (g_attachEvent) {
    g_attachEvent = false;
    if (g_usb.stage == STAGE_NO_DEVICE) {
      g_usb.stage = STAGE_ATTACHED;
      g_usb.verdict = V_ENUMERATING;
      g_usb.attachMs = millis();
      bump();
    }
  }
  if (g_removeEvent) {
    g_removeEvent = false;
    resetDevice();
  }

  // Enumeration watchdog: attach without reaching "mounted" in time.
  if (g_usb.verdict == V_ENUMERATING && millis() - g_usb.attachMs > ENUM_TIMEOUT_MS) {
    g_usb.verdict = V_ENUM_FAIL;
    g_usb.failStage = g_usb.stage;
    bump();
  }

  // Manufacturer then product string, one control transfer at a time, from the main loop.
  if (g_usb.stage == STAGE_MOUNTED && g_strTries < 40 && (int32_t)(millis() - g_strNextMs) >= 0) {
    if (g_strState == 0) {
      g_strTries++;
      g_strNextMs = millis() + 25;
      if (tuh_descriptor_get_manufacturer_string(g_strAddr, 0x0409, g_strBuf, sizeof g_strBuf,
                                                 stringDone, 0))
        g_strState = 1;
    } else if (g_strState == 2) {
      g_strTries++;
      g_strNextMs = millis() + 25;
      if (tuh_descriptor_get_product_string(g_strAddr, 0x0409, g_strBuf, sizeof g_strBuf,
                                            stringDone, 0))
        g_strState = 3;
    }
  }
}

const char* usbStageText(uint8_t stage) {
  switch (stage) {
    case STAGE_NO_DEVICE: return "none";
    case STAGE_ATTACHED: return "attach";
    case STAGE_DEVDESC: return "device desc";
    case STAGE_CFGDESC: return "config desc";
    case STAGE_MOUNTED: return "mounted";
  }
  return "?";
}

const char* usbSpeedText(uint8_t speed) {
  switch (speed) {
    case 0: return "FS 12M";
    case 1: return "LS 1.5M";
    case 2: return "HS";
  }
  return "?";
}
