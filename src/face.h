#pragma once

#include "esp_camera.h"

struct FaceResult {
    bool found = false;
    int width = 0;          // px, width of the chosen face box
    float score = 0;
    float eyeLeftX = 0;     // left/right as seen in the image
    float eyeRightX = 0;
    float noseX = 0;
};

void faceInit();
// Runs MSR01 + MNP01 on an RGB565 frame, keeps the largest face >= MIN_FACE_WIDTH.
FaceResult faceDetect(const camera_fb_t *fb);
