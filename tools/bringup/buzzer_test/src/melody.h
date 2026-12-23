// Flintstones theme as a note table. Transcription is approximate (by ear from memory).
// freq_hz 0 = rest. dur_ms is the full note slot; the player cuts GAP_MS off the end.
#pragma once
#include <stdint.h>

struct Note {
  uint16_t freq_hz;
  uint16_t dur_ms;
};

// Note frequencies (Hz, rounded), equal temperament.
enum : uint16_t {
  N_REST = 0,
  N_G4 = 392, N_A4 = 440, N_B4 = 494,
  N_C5 = 523, N_D5 = 587, N_E5 = 659, N_F5 = 698, N_G5 = 784, N_A5 = 880
};

// 112 bpm: quarter = 536 ms, eighth = 268 ms, half = 1072 ms.
static const uint16_t QUARTER = 536;
static const uint16_t EIGHTH = 268;
static const uint16_t HALF = 1072;

static const Note MELODY[] = {
  // "Flint-stones, meet the Flint-stones,"
  {N_G4, EIGHTH}, {N_C5, QUARTER}, {N_C5, EIGHTH}, {N_E5, QUARTER}, {N_C5, EIGHTH}, {N_D5, QUARTER}, {N_REST, EIGHTH},
  {N_G4, EIGHTH}, {N_C5, QUARTER}, {N_C5, EIGHTH}, {N_E5, QUARTER}, {N_C5, EIGHTH}, {N_D5, HALF}, {N_REST, QUARTER},
  // "they're the mod-ern Stone Age fam-i-ly"
  {N_G5, EIGHTH}, {N_G5, EIGHTH}, {N_G5, EIGHTH}, {N_E5, EIGHTH}, {N_F5, QUARTER}, {N_E5, EIGHTH}, {N_D5, QUARTER}, {N_REST, EIGHTH},
  {N_C5, EIGHTH}, {N_D5, EIGHTH}, {N_E5, EIGHTH}, {N_C5, EIGHTH}, {N_A4, EIGHTH}, {N_B4, EIGHTH}, {N_C5, HALF}, {N_REST, QUARTER},
  // "From the town of Bed-rock, they're a page right out of his-to-ry"
  {N_G4, EIGHTH}, {N_C5, QUARTER}, {N_C5, EIGHTH}, {N_E5, QUARTER}, {N_C5, EIGHTH}, {N_D5, HALF}, {N_REST, EIGHTH},
  {N_A5, EIGHTH}, {N_G5, EIGHTH}, {N_E5, EIGHTH}, {N_G5, EIGHTH}, {N_F5, QUARTER}, {N_E5, EIGHTH}, {N_D5, EIGHTH}, {N_C5, HALF},
};
