// All tunables in one place. Start values are estimates; adjust while testing.
#pragma once

#include <stdint.h>
#include "esp_camera.h"

// ---- Head pose -----------------------------------------------------------
constexpr float ENTER_TH = 0.25f;       // normalised yaw to enter LEFT/RIGHT
constexpr float EXIT_TH = 0.15f;        // normalised yaw to return to NEUTRAL
constexpr float EMA_ALPHA = 0.5f;       // smoothing, higher = faster but noisier
constexpr uint8_t CONFIRM_FRAMES = 2;   // frames before a state change
constexpr uint32_t LOST_HOLD_MS = 400;  // keep state after the face is lost
constexpr int MIN_FACE_WIDTH = 50;      // px, smaller faces are ignored
constexpr bool INVERT_YAW = true;       // swap left/right (true: unmirrored image, user's left = +yaw_raw)
constexpr uint32_t CAL_MS = 2000;       // start-up calibration duration

// ---- Camera --------------------------------------------------------------
constexpr framesize_t FRAME_SIZE = FRAMESIZE_QVGA;
constexpr int CAM_FB_COUNT = 2;         // 2 + GRAB_LATEST = fresh frames; 1 saves PSRAM
constexpr bool CAM_HMIRROR = false;     // mirror so "left" matches the user's left
constexpr bool CAM_VFLIP = false;

// ---- Output (BLE comes in the next step) ---------------------------------
enum class OutputMode : uint8_t { Hold, Tap, TapRepeat };
constexpr OutputMode OUTPUT_MODE = OutputMode::Hold;
constexpr uint32_t TAP_MS = 50;
constexpr uint32_t REPEAT_MS = 250;
constexpr const char *BLE_NAME = "HeadControl";

// ---- Debug / status ------------------------------------------------------
constexpr bool DEBUG_SERIAL = true;     // one CSV line per frame
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t HEAP_LOG_MS = 10000;
constexpr int PIN_STATUS_LED = 33;      // red LED, active LOW
constexpr int PIN_FLASH_LED = 4;        // keep off
