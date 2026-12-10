#pragma once
// Car scan: a read-only survey of what the car says, saved to flash.
//
//  Car scan    1. Listen: send nothing for LISTEN_S seconds and record every
//                 CAN frame on the OBD pins (what the car broadcasts).
//              2. Discover: ask the standard OBD-II questions only (mode 01
//                 supported PIDs and their values, mode 09 vehicle info,
//                 mode 03/07 codes from every computer that answers).
//              3. Save /scan.txt (summary) and /scan_frames.csv (frames).
//  Record tool Listen only, until stopped (max 10 min), with a scan tool on
//              the same port. Saves /tool.txt and /tool_frames.csv.
//
// Nothing is ever written to the car: listening sends nothing at all, and
// discovery only uses OBD read requests.
#include <Arduino.h>

enum ScanPhase : uint8_t { SC_IDLE, SC_LISTEN, SC_DISCOVER, SC_SAVING, SC_DONE, SC_FAILED };

struct ScanStatus {
  ScanPhase phase = SC_IDLE;
  bool tool = false;            // record-tool mode
  uint32_t phaseStart = 0;      // millis() the phase began
  uint32_t listenMs = 0;        // planned listen time
  uint32_t frames = 0;          // frames seen
  uint16_t ids = 0;             // distinct CAN IDs seen
  uint8_t ecus = 0;             // computers that answered 01 00
  uint16_t pidsDone = 0, pidsTotal = 0;
  uint32_t saveDone = 0, saveTotal = 0;
  uint32_t doneAt = 0;
  char msg[40] = "";
};

void scanStart(bool tool);      // stops normal OBD polling and starts the scan
void scanStop();                // ends listening early; what was seen is still saved
bool scanBusy();                // listening, discovering or saving
const ScanStatus& scanStatus();
void scanDumpSerial();          // prints the saved files over USB serial
void scanListFiles();
