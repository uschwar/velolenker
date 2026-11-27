#include "face.h"

#include "config.h"
#include "human_face_detect_mnp01.hpp"
#include "human_face_detect_msr01.hpp"

// Parameters as in the Arduino-ESP32 2.0.17 CameraWebServer example (two-stage).
static HumanFaceDetectMSR01 *s1 = nullptr;
static HumanFaceDetectMNP01 *s2 = nullptr;

// MNP01 keypoints: [x,y] pairs for left eye, mouth left, nose, right eye, mouth right.
static constexpr int KP_EYE_LEFT_X = 0;
static constexpr int KP_NOSE_X = 4;
static constexpr int KP_EYE_RIGHT_X = 6;

void faceInit() {
    s1 = new HumanFaceDetectMSR01(0.1F, 0.5F, 10, 0.2F);
    s2 = new HumanFaceDetectMNP01(0.5F, 0.3F, 5);
}

FaceResult faceDetect(const camera_fb_t *fb) {
    FaceResult r;
    if (!fb || fb->format != PIXFORMAT_RGB565) return r;

    const std::vector<int> shape = {(int)fb->height, (int)fb->width, 3};
    uint16_t *buf = (uint16_t *)fb->buf;
    std::list<dl::detect::result_t> &candidates = s1->infer(buf, shape);
    std::list<dl::detect::result_t> &results = s2->infer(buf, shape, candidates);

    r.candidates = candidates.size();
    int k = 0;
    for (const auto &c : candidates) {
        if (k >= FaceResult::MAX_CAND) break;
        if (c.box.size() < 4) continue;
        for (int j = 0; j < 4; j++) r.candBox[k][j] = c.box[j];
        r.candScore[k++] = c.score;
    }
    r.results = results.size();

    int bestW = 0;
    for (const auto &p : results) {
        if (p.box.size() < 4 || p.keypoint.size() < 10) continue;
        const int w = p.box[2] - p.box[0];
        if (w > r.widestAny) r.widestAny = w;
        if (w < MIN_FACE_WIDTH || w <= bestW) continue;
        bestW = w;
        r.found = true;
        r.width = w;
        r.score = p.score;
        r.eyeLeftX = p.keypoint[KP_EYE_LEFT_X];
        r.eyeRightX = p.keypoint[KP_EYE_RIGHT_X];
        r.noseX = p.keypoint[KP_NOSE_X];
    }
    return r;
}
