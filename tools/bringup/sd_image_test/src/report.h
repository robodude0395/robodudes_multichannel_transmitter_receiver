// Everything the diagnostics screen shows, filled in step by step.
#pragma once
#include <stdint.h>
#include "sd_card.h"

static const int REPORT_NOTES = 4;

struct FileNote {
  char name[13];
  char reason[16];
};

struct Report {
  uint32_t attempt;
  // SD card (raw SPI)
  bool sdTried;
  bool sdOk;
  SdDiag sd;
  // FatFs mount
  bool mountTried;
  int mountRes;        // FRESULT
  uint8_t fatType;     // 1 FAT12, 2 FAT16, 3 FAT32 (FatFs fs_type: 1,2,3)
  char label[12];
  uint32_t volMb;
  // Root directory
  bool dirTried;
  int dirRes;          // FRESULT
  uint32_t files;
  uint32_t bmps;
  // Candidates that failed, in directory order
  FileNote notes[REPORT_NOTES];
  uint32_t notesTotal;
  // Result
  bool shown;
  char shownName[13];
};
