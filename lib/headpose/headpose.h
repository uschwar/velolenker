// Head yaw estimation, smoothing, calibration and LEFT/NEUTRAL/RIGHT state machine.
// No Arduino/ESP dependencies so it can be unit-tested on the host (pio test -e native).
#pragma once

#include <cstdint>

enum class HeadState : uint8_t { Neutral, Left, Right };

const char *headStateName(HeadState s);

// Normalised nose offset relative to the eye centre, in units of eye distance.
// Returns NAN if the eyes are (almost) on top of each other.
float computeYawRaw(float eyeLeftX, float eyeRightX, float noseX);

struct HeadPoseParams {
    float enterTh = 0.25f;     // |yaw_s| above this enters LEFT/RIGHT
    float exitTh = 0.15f;      // |yaw_s| below this returns to NEUTRAL (must be < enterTh)
    float emaAlpha = 0.5f;     // smoothing factor, higher = faster
    uint8_t confirmFrames = 2; // consecutive frames before a state change
    uint32_t lostHoldMs = 400; // keep state this long after losing the face
    bool invertYaw = false;    // swap left/right
    uint8_t minCalSamples = 3; // calibration restarts if fewer samples were collected
};

class HeadPose {
public:
    explicit HeadPose(const HeadPoseParams &p = HeadPoseParams());

    // Median of yaw_raw over durationMs while the user looks straight ahead -> yaw0.
    void startCalibration(uint32_t nowMs, uint32_t durationMs);

    // Feed one frame. yawRaw is ignored when hasFace is false; a NAN yawRaw counts as no face.
    HeadState update(uint32_t nowMs, bool hasFace, float yawRaw);

    HeadState state() const { return state_; }
    bool calibrating() const { return calibrating_; }
    float yaw0() const { return yaw0_; }
    float yawSmoothed() const { return emaValid_ ? yawS_ : 0.0f; }
    void setInvert(bool inv) { p_.invertYaw = inv; }
    const HeadPoseParams &params() const { return p_; }

private:
    void resetTracking();
    HeadState target(float ys) const;

    HeadPoseParams p_;
    HeadState state_ = HeadState::Neutral;
    HeadState pending_ = HeadState::Neutral;
    uint8_t pendingCount_ = 0;

    bool emaValid_ = false;
    float yawS_ = 0.0f;
    float yaw0_ = 0.0f;

    bool everSeenFace_ = false;
    uint32_t lastFaceMs_ = 0;

    bool calibrating_ = false;
    uint32_t calStartMs_ = 0;
    uint32_t calDurationMs_ = 0;
    static constexpr int CAL_MAX = 64;
    float calSamples_[CAL_MAX] = {};
    uint32_t calCount_ = 0;
};
