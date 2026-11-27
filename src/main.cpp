#include <Arduino.h>
#include <math.h>

#include "camera.h"
#include "config.h"
#include "face.h"
#include "headpose.h"
#include "status.h"

static HeadPose s_pose;
static volatile float s_avgDetectMs = 0;
static volatile bool s_visionOk = false;
static volatile float s_brightness = 0;

// Mean luma (0..255) of a sparse pixel sample; tells a black/blank image apart from "no face".
static float frameBrightness(const camera_fb_t *fb) {
    const uint8_t *p = fb->buf;
    const size_t pixels = fb->len / 2;
    uint32_t sum = 0, n = 0;
    for (size_t i = 0; i < pixels; i += 97, n++) {
        const uint16_t v = (p[2 * i] << 8) | p[2 * i + 1]; // RGB565, big-endian
        const uint32_t r = (v >> 11) << 3, g = ((v >> 5) & 0x3F) << 2, b = (v & 0x1F) << 3;
        sum += (r * 77 + g * 150 + b * 29) >> 8;
    }
    return n ? (float)sum / n : 0;
}

static HeadPoseParams makeParams() {
    HeadPoseParams p;
    p.enterTh = ENTER_TH;
    p.exitTh = EXIT_TH;
    p.emaAlpha = EMA_ALPHA;
    p.confirmFrames = CONFIRM_FRAMES;
    p.lostHoldMs = LOST_HOLD_MS;
    p.invertYaw = INVERT_YAW;
    return p;
}

// Dump the frame as 2x-downsampled greyscale hex rows, framed by "#FRAME w h" / "#END".
static void dumpFrame(const camera_fb_t *fb, const FaceResult &face) {
    const int w = fb->width / 2, h = fb->height / 2;
    Serial.printf("#FRAME %d %d\n", w, h);
    char line[2 * 400 + 2];
    for (int y = 0; y < h; y++) {
        int k = 0;
        for (int x = 0; x < w; x++) {
            const size_t i = (size_t)(2 * y) * fb->width + 2 * x;
            const uint16_t v = (fb->buf[2 * i] << 8) | fb->buf[2 * i + 1];
            const uint32_t r = (v >> 11) << 3, g = ((v >> 5) & 0x3F) << 2, b = (v & 0x1F) << 3;
            k += sprintf(line + k, "%02x", (unsigned)((r * 77 + g * 150 + b * 29) >> 8));
        }
        line[k++] = '\n';
        Serial.write((const uint8_t *)line, k);
    }
    for (int k = 0; k < face.candidates && k < FaceResult::MAX_CAND; k++)
        Serial.printf("#CAND %d %d %d %d %.2f\n", face.candBox[k][0], face.candBox[k][1], face.candBox[k][2],
                      face.candBox[k][3], face.candScore[k]);
    Serial.println("#END");
}

// Camera + detection + head pose, pinned to core 1.
static void visionTask(void *) {
    uint32_t lastFrameMs = millis();
    float fps = 0;
    s_pose.startCalibration(millis(), CAL_MS);
    Serial.println("# calibrating, look straight ahead");

    for (;;) {
        if (g_flags.recalibrate) {
            g_flags.recalibrate = false;
            s_pose.startCalibration(millis(), CAL_MS);
        }

        camera_fb_t *fb = cameraGrab();
        if (!fb) {
            Serial.println("# WARN: frame grab failed");
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        const uint32_t t0 = millis();
        const FaceResult face = faceDetect(fb);
        const uint32_t t1 = millis();
        s_brightness = frameBrightness(fb);
        if (g_flags.dumpFrame) {
            g_flags.dumpFrame = false;
            dumpFrame(fb, face);
        }
        cameraRelease(fb); // give the buffer back as early as possible

        s_avgDetectMs = s_avgDetectMs == 0 ? (t1 - t0) : 0.9f * s_avgDetectMs + 0.1f * (t1 - t0);

        const float yawRaw = face.found ? computeYawRaw(face.eyeLeftX, face.eyeRightX, face.noseX) : NAN;
        const bool wasCalibrating = s_pose.calibrating();
        const HeadState state = s_pose.update(t1, face.found, yawRaw);
        if (wasCalibrating && !s_pose.calibrating())
            Serial.printf("# calibration done, yaw0=%.3f\n", s_pose.yaw0());

        const uint32_t now = millis();
        const uint32_t dt = now - lastFrameMs;
        lastFrameMs = now;
        if (dt > 0) fps = fps == 0 ? 1000.0f / dt : 0.8f * fps + 0.2f * (1000.0f / dt);

        // No BLE yet: treat as "connected" for the LED.
        if (s_pose.calibrating()) statusSetLed(LedPattern::FastBlink);
        else statusSetLed(face.found ? LedPattern::On : LedPattern::Off);

        statusPrintFrame(now, fps, face.found, face.width, yawRaw, s_pose.yawSmoothed(), state, false,
                         face.candidates, face.results, face.widestAny);
        vTaskDelay(1); // let loop() (serial commands, LED) run
    }
}

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(200);
    Serial.println();
    Serial.println("# velolenker starting (serial debug build, no BLE)");
    statusInit();
    statusLogMemory(0, 0);

    if (!cameraInit()) {
        Serial.println("# halted: camera init failed");
        return; // loop() keeps blinking slowly
    }
    faceInit();
    s_pose = HeadPose(makeParams());
    statusLogMemory(0, 0);
    statusPrintHeader();

    s_visionOk = true;
    xTaskCreatePinnedToCore(visionTask, "vision", 16384, nullptr, 1, nullptr, 1); // same prio as loop()
}

void loop() {
    static uint32_t lastMemLog = 0;
    const uint32_t now = millis();
    statusPollSerial();
    statusLedTick(now);
    if (now - lastMemLog >= HEAP_LOG_MS) {
        lastMemLog = now;
        if (s_visionOk) statusLogMemory(s_avgDetectMs, s_brightness);
    }
    delay(10);
}
