#include <cmath>
#include <unity.h>

#include "headpose.h"

void setUp() {}
void tearDown() {}

static HeadPoseParams fastParams() {
    HeadPoseParams p;
    p.emaAlpha = 1.0f; // no smoothing: easier to reason about thresholds
    p.confirmFrames = 2;
    return p;
}

// Feed `n` frames 100 ms apart starting at *t.
static HeadState feed(HeadPose &hp, uint32_t &t, int n, bool face, float yaw) {
    HeadState s = hp.state();
    for (int i = 0; i < n; i++, t += 100) s = hp.update(t, face, yaw);
    return s;
}

void test_yaw_raw_centered() {
    TEST_ASSERT_FLOAT_WITHIN(1e-6, 0.0f, computeYawRaw(100, 140, 120));
}

void test_yaw_raw_normalised_by_eye_distance() {
    // nose 10 px right of mid, eyes 40 px apart -> 0.25; same ratio at double scale
    TEST_ASSERT_FLOAT_WITHIN(1e-6, 0.25f, computeYawRaw(100, 140, 130));
    TEST_ASSERT_FLOAT_WITHIN(1e-6, 0.25f, computeYawRaw(200, 280, 260));
    TEST_ASSERT_FLOAT_WITHIN(1e-6, -0.25f, computeYawRaw(100, 140, 110));
}

void test_yaw_raw_degenerate_eyes() {
    TEST_ASSERT_TRUE(std::isnan(computeYawRaw(100, 100.5f, 100)));
}

void test_enter_left_and_right_after_confirm_frames() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 1, true, -0.4f));
    TEST_ASSERT_EQUAL(HeadState::Left, feed(hp, t, 1, true, -0.4f));
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 2, true, 0.0f));
    TEST_ASSERT_EQUAL(HeadState::Right, feed(hp, t, 2, true, 0.4f));
}

void test_hysteresis_holds_between_thresholds() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    feed(hp, t, 2, true, -0.4f);
    // -0.2 is inside (exit, enter): stays LEFT
    TEST_ASSERT_EQUAL(HeadState::Left, feed(hp, t, 10, true, -0.2f));
    // from NEUTRAL, -0.2 does not enter
    feed(hp, t, 2, true, 0.0f);
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 10, true, -0.2f));
}

void test_single_outlier_frame_is_ignored() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    feed(hp, t, 1, true, 0.5f);
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 1, true, 0.0f));
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 1, true, 0.5f));
}

void test_direct_switch_left_to_right() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    feed(hp, t, 2, true, -0.4f);
    TEST_ASSERT_EQUAL(HeadState::Right, feed(hp, t, 2, true, 0.4f));
}

void test_face_lost_holds_then_releases() {
    HeadPose hp(fastParams()); // lostHoldMs = 400
    uint32_t t = 0;
    feed(hp, t, 2, true, 0.4f);
    uint32_t lastFace = t - 100;
    TEST_ASSERT_EQUAL(HeadState::Right, hp.update(lastFace + 300, false, 0));
    TEST_ASSERT_EQUAL(HeadState::Neutral, hp.update(lastFace + 400, false, 0));
}

void test_nan_yaw_counts_as_lost() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    feed(hp, t, 2, true, 0.4f);
    TEST_ASSERT_EQUAL(HeadState::Neutral, hp.update(t + 1000, true, NAN));
}

void test_calibration_sets_offset() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    hp.startCalibration(t, 2000);
    TEST_ASSERT_TRUE(hp.calibrating());
    // user looks "straight" but the camera sees +0.3: must not trigger RIGHT
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 21, true, 0.3f));
    TEST_ASSERT_FALSE(hp.calibrating());
    TEST_ASSERT_FLOAT_WITHIN(1e-5, 0.3f, hp.yaw0());
    TEST_ASSERT_EQUAL(HeadState::Neutral, feed(hp, t, 5, true, 0.3f));
    TEST_ASSERT_EQUAL(HeadState::Right, feed(hp, t, 2, true, 0.7f));
}

void test_calibration_ignores_outliers() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    hp.startCalibration(t, 1000);
    const float vals[] = {0.10f, 0.12f, 0.9f, 0.11f, -0.7f, 0.10f, 0.12f, 0.11f, 0.10f, 0.12f, 0.11f};
    for (float v : vals) { hp.update(t, true, v); t += 100; }
    TEST_ASSERT_FALSE(hp.calibrating());
    TEST_ASSERT_FLOAT_WITHIN(0.011f, 0.11f, hp.yaw0());
}

void test_calibration_restarts_without_face() {
    HeadPose hp(fastParams());
    uint32_t t = 0;
    hp.startCalibration(t, 1000);
    feed(hp, t, 15, false, 0);
    TEST_ASSERT_TRUE(hp.calibrating());
    feed(hp, t, 11, true, 0.1f);
    TEST_ASSERT_FALSE(hp.calibrating());
    TEST_ASSERT_FLOAT_WITHIN(1e-5, 0.1f, hp.yaw0());
}

void test_invert_swaps_sides() {
    HeadPoseParams p = fastParams();
    p.invertYaw = true;
    HeadPose hp(p);
    uint32_t t = 0;
    TEST_ASSERT_EQUAL(HeadState::Left, feed(hp, t, 2, true, 0.4f));
}

void test_ema_smoothing() {
    HeadPoseParams p;
    p.emaAlpha = 0.5f;
    HeadPose hp(p);
    hp.update(0, true, 0.0f);
    hp.update(100, true, 1.0f);
    TEST_ASSERT_FLOAT_WITHIN(1e-6, 0.5f, hp.yawSmoothed());
    hp.update(200, true, 1.0f);
    TEST_ASSERT_FLOAT_WITHIN(1e-6, 0.75f, hp.yawSmoothed());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_yaw_raw_centered);
    RUN_TEST(test_yaw_raw_normalised_by_eye_distance);
    RUN_TEST(test_yaw_raw_degenerate_eyes);
    RUN_TEST(test_enter_left_and_right_after_confirm_frames);
    RUN_TEST(test_hysteresis_holds_between_thresholds);
    RUN_TEST(test_single_outlier_frame_is_ignored);
    RUN_TEST(test_direct_switch_left_to_right);
    RUN_TEST(test_face_lost_holds_then_releases);
    RUN_TEST(test_nan_yaw_counts_as_lost);
    RUN_TEST(test_calibration_sets_offset);
    RUN_TEST(test_calibration_ignores_outliers);
    RUN_TEST(test_calibration_restarts_without_face);
    RUN_TEST(test_invert_swaps_sides);
    RUN_TEST(test_ema_smoothing);
    return UNITY_END();
}
