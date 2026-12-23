// Bring-up test for the passive piezo buzzer: plays the Flintstones theme once after boot with
// the volume dropping every few notes, shows the state on the ST7735, then idles silent.
// Throwaway; separate from the main firmware. Arduino STM32 core.
//
// Buzzer: PA8 = TIM1_CH1. Volume = PWM duty (50 % loudest). Silence = timer paused, PA8 low.
// TFT: SPI2 PB13/PB14/PB15, CS PB12, DC PB10, RST PC13, BL PB8; SD_CS PB9 held high.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "melody.h"

static const uint8_t PIN_BUZZER = PA8;
static const uint8_t PIN_SPI2_MOSI = PB15, PIN_SPI2_MISO = PB14, PIN_SPI2_SCK = PB13;
static const uint8_t PIN_LCD_CS = PB12, PIN_LCD_DC = PB10, PIN_LCD_RST = PC13, PIN_LCD_BL = PB8;
static const uint8_t PIN_SD_CS = PB9;
static const uint8_t LCD_ROTATION = 1;  // landscape 160x128, same as sd_image_test
static const uint32_t LCD_SPI_HZ = 8000000;

#if defined(TFT_TAB_GREEN)
static const uint8_t TAB = INITR_GREENTAB;
#elif defined(TFT_TAB_RED)
static const uint8_t TAB = INITR_REDTAB;
#else
static const uint8_t TAB = INITR_BLACKTAB;
#endif

static SPIClass spi2(PIN_SPI2_MOSI, PIN_SPI2_MISO, PIN_SPI2_SCK);
static Adafruit_ST7735 tft(&spi2, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST);
static HardwareTimer buzzer_timer(TIM1);

static const uint16_t BLACK = 0x0000, WHITE = 0xFFFF, GREY = 0x8410;
static const uint16_t GREEN = 0x07E0, YELLOW = 0xFFE0, CYAN = 0x07FF, RED = 0xF800;

// ---- Notes -----------------------------------------------------------------
// Base octave 6 Hz for C D E F G A B; the '5' suffix doubles it (octave 7).
static const char NAMES[] = {'C', 'D', 'E', 'F', 'G', 'A', 'B'};
static const uint16_t BASE_HZ[] = {1047, 1175, 1319, 1397, 1568, 1760, 1976};

struct ParsedNote {
  char name[4];  // e.g. "G6", "C7"
  uint16_t hz;
  bool last;     // last note of its phrase
};

// Parses the next token at *p. Returns false at the end of the string.
static bool nextNote(const char*& p, ParsedNote& n) {
  while (*p == ' ') p++;
  if (!*p) return false;
  int idx = -1;
  for (int i = 0; i < 7; i++) if (NAMES[i] == *p) idx = i;
  p++;
  bool up = (*p == '5');
  if (up) p++;
  if (idx < 0) idx = 0;
  n.hz = up ? BASE_HZ[idx] * 2 : BASE_HZ[idx];
  n.name[0] = NAMES[idx];
  n.name[1] = up ? '7' : '6';
  n.name[2] = 0;
  while (*p == ' ') p++;
  n.last = (*p == 0);
  return true;
}

// ---- Buzzer ----------------------------------------------------------------
static void buzzer_off() {
  buzzer_timer.pause();
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

static void buzzer_on(uint16_t freq_hz, uint16_t duty_permille) {
  buzzer_timer.setMode(1, TIMER_OUTPUT_COMPARE_PWM1, PIN_BUZZER);
  buzzer_timer.setOverflow(freq_hz, HERTZ_FORMAT);
  uint32_t period = buzzer_timer.getOverflow(TICK_FORMAT);
  uint32_t ccr = (period * duty_permille) / 1000;
  if (ccr < 1) ccr = 1;  // smallest duty is at least one timer count
  buzzer_timer.setCaptureCompare(1, ccr, TICK_COMPARE_FORMAT);
  buzzer_timer.resume();
}

// ---- Display ---------------------------------------------------------------
static const int BAR_X = 2, BAR_W = 156;

static void drawStatic() {
  tft.fillScreen(BLACK);
  tft.setTextWrap(false);
  tft.setTextSize(1);
  tft.setTextColor(GREY, BLACK);
  tft.setCursor(0, 0);
  tft.print("BUZZER TEST  PA8 TIM1_CH1");
  tft.drawRect(BAR_X - 1, 53, BAR_W + 2, 12, WHITE);
  tft.drawRect(BAR_X - 1, 109, BAR_W + 2, 8, WHITE);
}

static void drawNote(const char* name, uint16_t hz) {
  char buf[16];
  tft.setTextSize(4);
  tft.setTextColor(YELLOW, BLACK);
  snprintf(buf, sizeof buf, "%-3s", name);
  tft.setCursor(2, 12);
  tft.print(buf);
  tft.setTextSize(2);
  tft.setTextColor(CYAN, BLACK);
  snprintf(buf, sizeof buf, "%4u Hz", hz);
  tft.setCursor(84, 20);
  tft.print(buf);
  tft.setTextSize(1);
}

static void drawVolume(int step) {  // step is 0-based
  char buf[32];
  uint16_t d = DUTY_PERMILLE[step];
  tft.setTextSize(1);
  tft.setTextColor(GREEN, BLACK);
  snprintf(buf, sizeof buf, "Vol %2d/%d  duty %2u.%u%%  ", step + 1, VOLUME_STEPS, d / 10, d % 10);
  tft.setCursor(2, 45);
  tft.print(buf);
  // Bar shrinks by one segment per step: full at step 1, one segment left at the last step.
  int w = BAR_W * (VOLUME_STEPS - step) / VOLUME_STEPS;
  tft.fillRect(BAR_X, 54, w, 10, GREEN);
  tft.fillRect(BAR_X + w, 54, BAR_W - w, 10, BLACK);
}

static void drawPhrase(const char* text) {
  tft.fillRect(0, 70, 160, 18, BLACK);
  tft.setTextWrap(true);
  tft.setTextColor(WHITE, BLACK);
  tft.setCursor(2, 71);
  tft.print(text);
  tft.setTextWrap(false);
}

static void drawProgress(int index, int total) {  // index is 1-based
  char buf[24];
  tft.setTextColor(GREY, BLACK);
  snprintf(buf, sizeof buf, "Note %2d/%d  ", index, total);
  tft.setCursor(2, 92);
  tft.print(buf);
  int w = BAR_W * index / total;
  tft.fillRect(BAR_X, 110, w, 6, CYAN);
}

static void drawDone() {
  tft.fillRect(0, 10, 160, 118, BLACK);
  tft.setTextSize(4);
  tft.setTextColor(GREEN, BLACK);
  tft.setCursor(30, 40);
  tft.print("DONE");
  tft.setTextSize(1);
  tft.setTextColor(GREY, BLACK);
  tft.setCursor(2, 90);
  tft.print("Silent. Reset to replay.");
}

// ---- Main ------------------------------------------------------------------
static int countNotes() {
  int total = 0;
  ParsedNote n;
  for (int i = 0; i < PHRASE_COUNT; i++) {
    const char* p = PHRASES[i].notes;
    while (nextNote(p, n)) total++;
  }
  return total;
}

void setup() {
  buzzer_off();
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);  // SD shares SPI2: keep it deselected
  pinMode(PIN_LCD_CS, OUTPUT);
  digitalWrite(PIN_LCD_CS, HIGH);
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);
  tft.setSPISpeed(LCD_SPI_HZ);
  tft.initR(TAB);
  tft.setRotation(LCD_ROTATION);
  drawStatic();

  const int total = countNotes();
  int shown_step = -1;
  int index = 0;
  drawProgress(0, total);
  delay(500);  // short pause after power-up

  for (int i = 0; i < PHRASE_COUNT; i++) {
    drawPhrase(PHRASES[i].text);
    const char* p = PHRASES[i].notes;
    ParsedNote n;
    while (nextNote(p, n)) {
      int step = index / NOTES_PER_STEP;
      if (step >= VOLUME_STEPS) step = VOLUME_STEPS - 1;
      index++;
      // Draw first, while silent, so the SPI traffic never delays a note.
      drawNote(n.name, n.hz);
      if (step != shown_step) { drawVolume(step); shown_step = step; }
      drawProgress(index, total);

      uint16_t slot = n.last ? LAST_NOTE_MS : NOTE_MS;
      buzzer_on(n.hz, DUTY_PERMILLE[step]);
      delay(slot - GAP_MS);
      buzzer_off();
      delay(GAP_MS);
    }
    delay(PHRASE_PAUSE_MS);
  }
  buzzer_off();
  drawDone();
}

void loop() {
  __WFI();  // idle forever; buzzer stays silent
}
