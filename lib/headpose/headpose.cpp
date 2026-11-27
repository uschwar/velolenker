#include "headpose.h"

#include <algorithm>
#include <cmath>

const char *headStateName(HeadState s) {
    switch (s) {
    case HeadState::Left: return "LEFT";
    case HeadState::Right: return "RIGHT";
    default: return "NEUTRAL";
    }
}

float computeYawRaw(float eyeLeftX, float eyeRightX, float noseX) {
    const float eyeDist = std::fabs(eyeRightX - eyeLeftX);
    if (eyeDist < 1.0f) return NAN;
    const float eyeMid = 0.5f * (eyeLeftX + eyeRightX);
    return (noseX - eyeMid) / eyeDist;
}

HeadPose::HeadPose(const HeadPoseParams &p) : p_(p) {}

void HeadPose::startCalibration(uint32_t nowMs, uint32_t durationMs) {
    calibrating_ = true;
    calStartMs_ = nowMs;
    calDurationMs_ = durationMs;
    calCount_ = 0;
    resetTracking();
}

void HeadPose::resetTracking() {
    state_ = HeadState::Neutral;
    pending_ = HeadState::Neutral;
    pendingCount_ = 0;
    emaValid_ = false;
    yawS_ = 0.0f;
}

HeadState HeadPose::target(float ys) const {
    switch (state_) {
    case HeadState::Left:
        if (ys > p_.enterTh) return HeadState::Right;
        if (ys > -p_.exitTh) return HeadState::Neutral;
        return HeadState::Left;
    case HeadState::Right:
        if (ys < -p_.enterTh) return HeadState::Left;
        if (ys < p_.exitTh) return HeadState::Neutral;
        return HeadState::Right;
    default:
        if (ys < -p_.enterTh) return HeadState::Left;
        if (ys > p_.enterTh) return HeadState::Right;
        return HeadState::Neutral;
    }
}

HeadState HeadPose::update(uint32_t nowMs, bool hasFace, float yawRaw) {
    if (hasFace && std::isnan(yawRaw)) hasFace = false;

    if (calibrating_) {
        if (hasFace && calCount_ < CAL_MAX) calSamples_[calCount_++] = yawRaw;
        if (nowMs - calStartMs_ >= calDurationMs_) {
            if (calCount_ >= p_.minCalSamples) {
                float *b = calSamples_, *e = calSamples_ + calCount_, *mid = b + calCount_ / 2;
                std::nth_element(b, mid, e);
                yaw0_ = *mid; // median: robust against single bad landmark frames
                calibrating_ = false;
            } else {
                startCalibration(nowMs, calDurationMs_); // no face seen yet: try again
            }
        }
        return state_; // always NEUTRAL while calibrating
    }

    if (!hasFace) {
        if (!everSeenFace_ || nowMs - lastFaceMs_ >= p_.lostHoldMs) resetTracking();
        return state_;
    }
    everSeenFace_ = true;
    lastFaceMs_ = nowMs;

    float yaw = yawRaw - yaw0_;
    if (p_.invertYaw) yaw = -yaw;

    if (!emaValid_) {
        yawS_ = yaw;
        emaValid_ = true;
    } else {
        yawS_ = p_.emaAlpha * yaw + (1.0f - p_.emaAlpha) * yawS_;
    }

    const HeadState t = target(yawS_);
    if (t == state_) {
        pendingCount_ = 0;
    } else {
        if (t != pending_) {
            pending_ = t;
            pendingCount_ = 0;
        }
        if (++pendingCount_ >= p_.confirmFrames) {
            state_ = t;
            pendingCount_ = 0;
        }
    }
    return state_;
}
