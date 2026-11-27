#pragma once

#include "esp_camera.h"

bool cameraInit();
camera_fb_t *cameraGrab();
void cameraRelease(camera_fb_t *fb);
