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
// Debug globals added by the local patch in lib/tinyusb hcd_dwc2.c.
extern "C" {
extern volatile uint32_t hcd_dbg_hcint;
extern volatile uint8_t hcd_dbg_xres;
extern volatile uint32_t hcd_dbg_xfers;
}
namespace {
const uint32_t POLL_AFTER_MS = 300;    // no interrupt report this long after arming: start polling
const uint32_t POLL_PERIOD_MS = 15;    // GET_REPORT spacing per interface
const uint32_t CTRL_TIMEOUT_MS = 500;  // give up waiting for one of our own control requests
const uint16_t POLL_BUF = 64;
uint8_t g_ctlBuf[POLL_BUF] __attribute__((aligned(4)));  // GET_REPORT data
// One control request of ours at a time: 0 none, 1 SET_IDLE, 2 GET_REPORT.
uint8_t g_ctlKind = 0;
uint8_t g_ctlIdx = 0;
uint32_t g_ctlStartMs = 0;
uint32_t g_siNextMs = 0;
uint32_t g_rearmMs = 0;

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
  g_ctlKind = 0;
  hcd_dbg_hcint = 0;
  hcd_dbg_xres = 0xFF;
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
  s.armTries++;
  if (tuh_hid_receive_report(s.daddr, idx)) {
    s.armState = 1;
    s.recvRv = 1;
  } else {
    s.armState = 2;
    s.recvRv = 0;
    s.armFails++;
  }
}
// One report (interrupt IN or polled GET_REPORT) into the shared decode path.
void deliverReport(HidSlot& s, const uint8_t* report, uint16_t len, bool viaPoll) {
  s.rxCount++;
  s.lastLen = len;
  s.rawLen = len > sizeof s.raw ? (uint8_t)sizeof s.raw : (uint8_t)len;
  memset(s.raw, 0, sizeof s.raw);
  memcpy(s.raw, report, s.rawLen);
  if (!viaPoll && len > 0) {
    s.intEver = true;  // the interrupt path works: latch INT mode, stop polling
    s.pollMode = false;
  }
  if (s.parse == HP_OK) {
    if (!hidDecode(s.desc, s.live, report, len)) s.decFails++;
  } else {
    s.live.reports++;
  }
}
// Control request completions. Run inside tuh_task.
void ctlDone(tuh_xfer_t* x) {
  const uint8_t kind = g_ctlKind;
  g_ctlKind = 0;
  const uint8_t idx = g_ctlIdx;
  if (idx >= USB_MAX_HID) return;
  HidSlot& s = g_usb.slots[idx];
  if (!s.active || s.daddr != x->daddr) return;
  const bool ok = x->result == XFER_RESULT_SUCCESS;
  if (kind == 1) {
    s.siState = ok ? 2 : 3;  // a stall is a valid answer to SET_IDLE; only the mark changes
  } else if (kind == 2) {
    if (ok && x->actual_len > 0) {
      s.pollOk++;
      deliverReport(s, g_ctlBuf, (uint16_t)x->actual_len, true);
    } else {
      s.pollFail++;
    }
  }
}
bool ctlStart(HidSlot& s, uint8_t kind, uint8_t reportId, uint16_t len) {
  const uint8_t idx = (uint8_t)(&s - g_usb.slots);
  tusb_control_request_t req;
  memset(&req, 0, sizeof req);
  req.wIndex = tu_htole16(s.itfNum);
  req.bmRequestType_bit.recipient = TUSB_REQ_RCPT_INTERFACE;
  req.bmRequestType_bit.type = TUSB_REQ_TYPE_CLASS;
  if (kind == 1) {  // SET_IDLE(0, all reports)
    req.bmRequestType_bit.direction = TUSB_DIR_OUT;
    req.bRequest = HID_REQ_CONTROL_SET_IDLE;
    req.wValue = 0;
    req.wLength = 0;
  } else {  // GET_REPORT, Input report
    req.bmRequestType_bit.direction = TUSB_DIR_IN;
    req.bRequest = HID_REQ_CONTROL_GET_REPORT;
    req.wValue = tu_htole16((uint16_t)((HID_REPORT_TYPE_INPUT << 8) | reportId));
    req.wLength = tu_htole16(len);
    memset(g_ctlBuf, 0, sizeof g_ctlBuf);
  }
  tuh_xfer_t x;
  memset(&x, 0, sizeof x);
  x.daddr = s.daddr;
  x.ep_addr = 0;
  x.setup = &req;
  x.buffer = kind == 2 ? g_ctlBuf : NULL;
  x.complete_cb = ctlDone;
  g_ctlKind = kind;
  g_ctlIdx = idx;
  g_ctlStartMs = millis();
  if (!tuh_control_xfer(&x)) {
    g_ctlKind = 0;
    return false;
  }
  return true;
}
// Report ID and byte length to ask for with GET_REPORT, cycling through the descriptor's reports.
void pollTarget(HidSlot& s, uint8_t& id, uint16_t& len) {
  id = 0;
  len = 8;
  if (s.parse == HP_OK && s.desc.nReports > 0) {
    if (s.pollIdx >= s.desc.nReports) s.pollIdx = 0;
    const HidReport& r = s.desc.reports[s.pollIdx++];
    id = s.desc.usesIds ? r.id : 0;
    len = (uint16_t)((r.bits + 7) / 8 + (s.desc.usesIds ? 1 : 0));
  }
  if (len < 1) len = 1;
  if (len > POLL_BUF) len = POLL_BUF;
}
// Main-loop housekeeping for mounted HID interfaces: re-arm, SET_IDLE record, INT to POLL fallback.
void hidService(uint32_t now) {
  if (g_ctlKind != 0 && now - g_ctlStartMs > CTRL_TIMEOUT_MS) g_ctlKind = 0;  // lost completion
  const bool rearmDue = now - g_rearmMs >= 5;
  if (rearmDue) g_rearmMs = now;
  for (int i = 0; i < USB_MAX_HID; i++) {
    HidSlot& s = g_usb.slots[i];
    if (!s.active) continue;
    // Endpoint idle although it should be waiting: arm again (a failed arm must not end the test).
    if (rearmDue && (s.armState == 2 || tuh_hid_receive_ready(s.daddr, (uint8_t)i))) armReceive(s);
    // SET_IDLE(0): result only recorded. Retry a few times while the control pipe is busy.
    if (s.siState == 0 && g_ctlKind == 0 && (int32_t)(now - g_siNextMs) >= 0) {
      g_siNextMs = now + 10;
      if (ctlStart(s, 1, 0, 0)) s.siState = 1;
      else if (++s.siTries >= 20) s.siState = 3;
    }
    if (!s.intEver && !s.pollMode && now - s.armMs > POLL_AFTER_MS && s.siState >= 2) {
      s.pollMode = true;
      s.nextPollMs = now;
    }
    if (s.pollMode && g_ctlKind == 0 && (int32_t)(now - s.nextPollMs) >= 0) {
      uint8_t id;
      uint16_t len;
      pollTarget(s, id, len);
      s.nextPollMs = now + POLL_PERIOD_MS;
      if (!ctlStart(s, 2, id, len)) s.nextPollMs = now + 2;  // control pipe busy: try again soon
    }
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
  // Facts from the configuration descriptor (read before mount).
  tuh_itf_info_t info;
  if (tuh_hid_itf_get_info(daddr, idx, &info)) {
    s.itfNum = info.desc.bInterfaceNumber;
    s.itfSub = info.desc.bInterfaceSubClass;
    for (int k = 0; k < g_usb.cls.n; k++) {
      if (g_usb.cls.ifs[k].number == s.itfNum) {
        s.epIn = g_usb.cls.ifs[k].epIn;
        s.epMps = g_usb.cls.ifs[k].epMps;
        s.epInterval = g_usb.cls.ifs[k].epInterval;
      }
    }
  }
  s.recvRv = 2;
  s.armMs = millis();
  hcd_dbg_hcint = 0;
  hcd_dbg_xres = 0xFF;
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
    deliverReport(s, report, len, false);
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
  hidService(millis());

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
uint32_t usbDbgHcint() { return hcd_dbg_hcint; }
uint8_t usbDbgXres() { return hcd_dbg_xres; }
