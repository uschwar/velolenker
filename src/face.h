#pragma once

#include "esp_camera.h"

struct FaceResult {
    bool found = false;
    int width = 0;          // px, width of the chosen face box
    float score = 0;
    float eyeLeftX = 0;     // left/right as seen in the image
    float eyeRightX = 0;
    float noseX = 0;
    // diagnostics
    int candidates = 0;     // boxes after stage 1 (MSR01)
    int results = 0;        // faces after stage 2 (MNP01), before the size filter
    int widestAny = 0;      // px, widest stage-2 face before the size filter
    static constexpr int MAX_CAND = 4;
    int candBox[MAX_CAND][4] = {}; // stage-1 boxes x0,y0,x1,y1 (first MAX_CAND)
    float candScore[MAX_CAND] = {};
};

void faceInit();
// Runs MSR01 + MNP01 on an RGB565 frame, keeps the largest face >= MIN_FACE_WIDTH.
FaceResult faceDetect(const camera_fb_t *fb);
