// Bring-up test for the passive piezo buzzer: plays the Flintstones theme once
// after boot, then idles with the buzzer silent. Throwaway; separate from the main firmware.
// Arduino STM32 core, HardwareTimer on TIM1.
//
// Buzzer: PA8 = TIM1_CH1 (docs/design-hardware.md pin map). PWM at the note
// frequency, 50 % duty. Silence = timer stopped and PA8 driven low.
#include <Arduino.h>
#include "melody.h"

static const uint32_t PIN_BUZZER = PA8;
static const uint16_t GAP_MS = 30;  // silence at the end of each note

static HardwareTimer buzzer_timer(TIM1);

static void buzzer_off() {
  buzzer_timer.pause();
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

static void buzzer_on(uint16_t freq_hz) {
  buzzer_timer.setMode(1, TIMER_OUTPUT_COMPARE_PWM1, PIN_BUZZER);
  buzzer_timer.setOverflow(freq_hz, HERTZ_FORMAT);
  buzzer_timer.setCaptureCompare(1, 50, PERCENT_COMPARE_FORMAT);
  buzzer_timer.resume();
}

void setup() {
  buzzer_off();
  delay(500);  // short pause after power-up
  for (const Note& n : MELODY) {
    if (n.freq_hz == N_REST) {
      delay(n.dur_ms);
      continue;
    }
    buzzer_on(n.freq_hz);
    delay(n.dur_ms > GAP_MS ? n.dur_ms - GAP_MS : n.dur_ms);
    buzzer_off();
    delay(GAP_MS);
  }
  buzzer_off();
}

void loop() {
  __WFI();  // idle forever; SysTick wakes it, buzzer stays silent
}
