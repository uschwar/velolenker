#pragma once

#include <stdint.h>
#include "config.h"
#include "headpose.h"

enum class LedPattern : uint8_t { SlowBlink, Off, On, FastBlink };

struct StatusFlags {
    volatile bool recalibrate = false; // 'c'
    volatile bool testMode = false;    // 't'
    volatile OutputMode outputMode = OUTPUT_MODE; // 'm'
    volatile bool dumpFrame = false;   // 'f'
};

extern StatusFlags g_flags;

void statusInit();
void statusPollSerial();                 // handle single-char commands
void statusSetLed(LedPattern p);
void statusLedTick(uint32_t nowMs);      // call often from loop()
void statusPrintHeader();
void statusPrintFrame(uint32_t tMs, float fps, bool face, int faceW, float yawRaw, float yawS,
                      HeadState state, bool ble, int cand, int res, int widestAny);
void statusLogMemory(float avgDetectMs, float brightness);
const char *outputModeName(OutputMode m);
