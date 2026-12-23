// Flintstones theme as a phrase table (the user's note list). Easy to edit: one row per phrase.
// Notes are space-separated tokens: a letter C D E F G A B, optionally followed by '5'.
//   plain letter = base octave (octave 6, 1047..1976 Hz)
//   letter + '5' = one octave up (octave 7)
// Base octave 6 puts the tune in the 1 to 4 kHz range where a piezo is loud.
#pragma once
#include <stdint.h>

struct Phrase {
  const char* text;   // lyric / phrase name shown on the TFT
  const char* notes;  // note tokens
};

static const Phrase PHRASES[] = {
  {"Flintstones",                       "G C"},
  {"Meet the Flintstones",              "C5 A G C"},
  {"They're the modern Stone Age family", "G F E E F G C D E"},
  {"From the town of Bedrock",          "G C C5 A G C"},
  {"They're a page right out of history", "G F E E F G C D C"},
  {"Let's ride",                        "B E"},
  {"With the family down the street",   "C5 B B A A B A"},
  {"Through the",                       "A D"},
  {"Courtesy of Fred's two feet",       "B A A G G A G"},
  {"When you're with the Flintstones",  "G C C5 A G C"},
  {"Have a yabba-dabba-doo time",       "G F E E F G C D"},
  {"A dabba-doo time",                  "E F G C D"},
  {"We'll have a gay old time",         "E F G C5 D5 C5"},
};
static const int PHRASE_COUNT = sizeof(PHRASES) / sizeof(PHRASES[0]);

// Rhythm (even notes, longer last note of each phrase).
static const uint16_t NOTE_MS = 200;         // note slot, includes the silent gap at its end
static const uint16_t LAST_NOTE_MS = 450;    // last note of a phrase
static const uint16_t GAP_MS = 60;           // silence at the end of each note slot
static const uint16_t PHRASE_PAUSE_MS = 150; // extra silence between phrases

// Volume: duty in permille of the PWM period. 500 = 50 % = loudest for a piezo.
// One step down every NOTES_PER_STEP notes; the last step is held to the end.
static const uint16_t DUTY_PERMILLE[] = {500, 360, 260, 190, 140, 100, 72, 52, 38,
                                         28,  20,  15,  11,  8,   6,   4,  3,  2};
static const int VOLUME_STEPS = sizeof(DUTY_PERMILLE) / sizeof(DUTY_PERMILLE[0]);
static const int NOTES_PER_STEP = 4;
