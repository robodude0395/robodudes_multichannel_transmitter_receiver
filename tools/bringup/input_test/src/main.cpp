// Quick bring-up test: reads every transmitter input and prints it on USART1.
// Throwaway; separate from the main firmware. Arduino STM32 core + Wire only.
//
// UART : USART1, PA9 = TX, PA10 = RX, 115200 8N1 (USB-serial adapter)
// I2C  : I2C1, PB6 = SCL, PB7 = SDA, 400 kHz, TCA9555 at 0x20
// ADC  : 12-bit raw, PA0..PA5 axes, PA6/PA7 pots, PB0 battery sense
#include <Arduino.h>
#include <Wire.h>

static Uart Console(PA10, PA9);  // HardwareSerial on this core: (RX, TX)

static const uint8_t TCA_ADDR = 0x20;

// Expander word = P0 (low byte) | P1 << 8. Bit order from the schematic
// (inputs.kicad_sch, U404 netlist). Inputs are active low: 10k pull-up to
// +3V3, switch to GND, so pressed = bit reads 0.
static const char* const NAMES[16] = {
  "STICK_BTN_L", "STICK_BTN_R", "TOG1", "TOG2",              // P0.0..P0.3
  "TRIG1", "TRIG2", "DPAD_L_UP", "DPAD_L_DOWN",              // P0.4..P0.7
  "DPAD_L_LEFT", "DPAD_L_RIGHT", "DPAD_R_UP", "DPAD_R_DOWN", // P1.0..P1.3
  "DPAD_R_LEFT", "DPAD_R_RIGHT", "SPARE_P16", "SPARE_P17"    // P1.4..P1.7
};
static const uint16_t USED_MASK = 0x3FFF;  // P1.6/P1.7 float or are unconnected

// Analog inputs: 6 axes, 2 pots, battery sense.
static const uint32_t ANALOG_PINS[9] = {PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PB0};

// VBAT divider: R113 = R114 = 100k (schematic), so Vcell = 2 * Vpin.
// Assumes 3.3 V reference (no VREFINT correction, no factory calibration).
static const uint32_t VREF_MV = 3300;
static const uint32_t DIV_NUM = 2;

static bool expanderOk = false;
static uint16_t lastWord = 0xFFFF;  // pressed = 0, so all-released = 1s

// Read both TCA9555 input registers (command 0x00). Returns false on any error.
static bool readExpander(uint16_t &word) {
  Wire.beginTransmission(TCA_ADDR);
  Wire.write((uint8_t)0x00);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)TCA_ADDR, 2) != 2) return false;
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  word = (uint16_t)(hi << 8) | lo;
  return true;
}

static void printBinary16(uint16_t w) {
  for (int i = 15; i >= 0; i--) {
    Console.print((w >> i) & 1);
    if (i == 8) Console.print('_');
  }
}

static void scanI2c() {
  Console.println("I2C scan:");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Console.print("  found 0x");
      Console.println(a, HEX);
      found++;
    }
  }
  if (!found) Console.println("  no devices (check SDA/SCL wiring and pull-ups)");
}

void setup() {
  Console.begin(115200);
  delay(200);
  Console.println();
  Console.println("=== Transmitter input bring-up test ===");
  Console.println("USART1 115200 8N1. ADC raw 12-bit. Pressed = bit 0 (active low).");

  analogReadResolution(12);
  Wire.setSDA(PB7);
  Wire.setSCL(PB6);
  Wire.begin();
  Wire.setClock(400000);
  Wire.setTimeout(10);  // bounded wait so a stuck bus cannot hang us

  scanI2c();
  uint16_t w;
  expanderOk = readExpander(w);
  if (expanderOk) {
    Console.println("TCA9555 at 0x20: OK");
    lastWord = w;
  } else {
    Console.println("ERROR: TCA9555 at 0x20 did not ACK. Digital inputs unavailable; analog still reported.");
  }
}

void loop() {
  static uint32_t nextPrint = 0;
  static uint32_t nextProbe = 0;
  uint32_t now = millis();

  // Poll the expander every loop pass (about 1 ms I2C transfer) for edges.
  uint16_t w = lastWord;
  bool ok = readExpander(w);
  if (ok && !expanderOk) {
    Console.println("TCA9555 recovered");
    lastWord = w;
  }
  if (!ok && expanderOk) Console.println("ERROR: TCA9555 read failed");
  expanderOk = ok;

  if (ok) {
    uint16_t diff = (w ^ lastWord) & USED_MASK;
    for (int i = 0; i < 16; i++) {
      if (diff & (1u << i)) {
        Console.print("CHANGED: ");
        Console.print(NAMES[i]);
        Console.println((w & (1u << i)) ? " released" : " pressed");
      }
    }
    lastWord = w;
  } else if ((int32_t)(now - nextProbe) >= 0) {
    nextProbe = now + 2000;
    Console.println("ERROR: TCA9555 not responding (0x20)");
  }

  if ((int32_t)(now - nextPrint) >= 0) {
    nextPrint = now + 100;  // about 10 Hz

    uint16_t raw[9];
    for (int i = 0; i < 9; i++) raw[i] = analogRead(ANALOG_PINS[i]);
    uint32_t vbat_mv = (uint32_t)raw[8] * VREF_MV * DIV_NUM / 4095;

    Console.print("AX:");
    for (int i = 0; i < 6; i++) { Console.print(' '); Console.print(raw[i]); }
    Console.print(" POT: "); Console.print(raw[6]);
    Console.print(' ');      Console.print(raw[7]);
    Console.print(" VBAT: "); Console.print(raw[8]);
    Console.print(" ("); Console.print(vbat_mv); Console.print(" mV approx)");

    if (expanderOk) {
      Console.print(" IO:");
      printBinary16(lastWord);
      Console.print(" PRESSED:");
      bool any = false;
      for (int i = 0; i < 14; i++) {
        if (!(lastWord & (1u << i))) {
          Console.print(' '); Console.print(NAMES[i]);
          any = true;
        }
      }
      if (!any) Console.print(" -");
    } else {
      Console.print(" IO: n/a (expander error)");
    }
    Console.println();
  }
}
