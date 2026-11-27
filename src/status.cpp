#include "status.h"

#include <Arduino.h>
#include <math.h>

StatusFlags g_flags;
static volatile LedPattern s_pattern = LedPattern::SlowBlink;

const char *outputModeName(OutputMode m) {
    switch (m) {
    case OutputMode::Tap: return "TAP";
    case OutputMode::TapRepeat: return "TAP_REPEAT";
    default: return "HOLD";
    }
}

static void printHelp() {
    Serial.println("# commands: c=recalibrate  t=test mode on/off  m=cycle output mode  f=dump frame  ?=help");
}

void statusInit() {
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, HIGH); // active LOW -> off
    pinMode(PIN_FLASH_LED, OUTPUT);
    digitalWrite(PIN_FLASH_LED, LOW);
    printHelp();
}

void statusPollSerial() {
    while (Serial.available()) {
        switch (Serial.read()) {
        case 'c':
            g_flags.recalibrate = true;
            Serial.println("# recalibrating, look straight ahead");
            break;
        case 't':
            g_flags.testMode = !g_flags.testMode;
            Serial.printf("# test mode %s\n", g_flags.testMode ? "ON (no keys sent)" : "OFF");
            break;
        case 'm': {
            OutputMode m = g_flags.outputMode;
            m = m == OutputMode::Hold ? OutputMode::Tap
                : m == OutputMode::Tap ? OutputMode::TapRepeat
                                       : OutputMode::Hold;
            g_flags.outputMode = m;
            Serial.printf("# output mode %s\n", outputModeName(m));
            break;
        }
        case 'f':
            g_flags.dumpFrame = true;
            break;
        case '?':
        case 'h':
            printHelp();
            break;
        default:
            break; // ignore newlines etc.
        }
    }
}

void statusSetLed(LedPattern p) { s_pattern = p; }

void statusLedTick(uint32_t nowMs) {
    bool on;
    switch (s_pattern) {
    case LedPattern::On: on = true; break;
    case LedPattern::Off: on = false; break;
    case LedPattern::FastBlink: on = (nowMs / 100) % 2; break;
    default: on = (nowMs / 500) % 2; break;
    }
    digitalWrite(PIN_STATUS_LED, on ? LOW : HIGH);
}

void statusPrintHeader() {
    if (DEBUG_SERIAL) Serial.println("t_ms,fps,face,face_w,yaw_raw,yaw_s,state,ble,cand,res,w_any");
}

void statusPrintFrame(uint32_t tMs, float fps, bool face, int faceW, float yawRaw, float yawS,
                      HeadState state, bool ble, int cand, int res, int widestAny) {
    if (!DEBUG_SERIAL) return;
    Serial.printf("%lu,%.1f,%d,%d,%.3f,%.3f,%s,%d,%d,%d,%d\n", (unsigned long)tMs, fps, face ? 1 : 0, faceW,
                  isnan(yawRaw) ? 0.0f : yawRaw, yawS, headStateName(state), ble ? 1 : 0, cand, res, widestAny);
}

void statusLogMemory(float avgDetectMs, float brightness) {
    Serial.printf("# heap free=%u min=%u largest=%u | psram free=%u min=%u | detect avg %.0f ms | brightness %.0f\n",
                  ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), ESP.getFreePsram(),
                  ESP.getMinFreePsram(), avgDetectMs, brightness);
}
