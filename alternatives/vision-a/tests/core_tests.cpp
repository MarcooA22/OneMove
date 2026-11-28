#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>

#include "motion_access.h"
using namespace motionaccess;
#define CHECK(x)                                                             \
  do {                                                                       \
    if (!(x))                                                                \
      throw std::runtime_error(std::string("check failed: ") + #x + " at " + \
                               std::to_string(__LINE__));                    \
  } while (false)
void throws(const std::function<void()>& f) {
  bool failed = false;
  try {
    f();
  } catch (const std::exception&) {
    failed = true;
  }
  CHECK(failed);
}
Features neutral(int64_t t) {
  Features f;
  f.valid = true;
  f.quality = .95f;
  f.timestampMs = t;
  f.mouthAspect = .03f;
  f.leftEar = f.rightEar = .28f;
  return f;
}
CalibrationProfile enabled() {
  auto p = defaultProfile();
  for (auto& c : p.gestures) c.enabled = true;
  return p;
}
int run(GestureEngine& e, int64_t begin, int64_t end,
        const std::function<void(Features&)>& change = {}) {
  int count = 0;
  for (int64_t t = begin; t <= end; t += 25) {
    auto f = neutral(t);
    if (change) change(f);
    count += static_cast<int>(e.process(f).size());
  }
  return count;
}
void arm(GestureEngine& e) { CHECK(run(e, 0, 400) == 0); }
void restCalibration(CalibrationEngine& c) {
  c.startCalibration("REST");
  for (int64_t t = 0; t <= 2500; t += 50) CHECK(c.captureCalibrationSample(neutral(t)));
  CHECK(c.finishCalibration().accepted);
}
void repetition(CalibrationEngine& c, int64_t t, float mouth = .5f, float yaw = 0) {
  for (int i = 0; i < 15; ++i) {
    auto f = neutral(t + i * 50);
    f.mouthAspect = mouth;
    f.yawProxy = yaw;
    CHECK(c.captureCalibrationSample(f));
  }
  CHECK(c.markRepetition());
}
int main() {
  int passed = 0, failed = 0;
  auto test = [&](const char* n, const std::function<void()>& f) {
    try {
      f();
      ++passed;
      std::cout << "PASS " << n << '\n';
    } catch (const std::exception& e) {
      ++failed;
      std::cout << "FAIL " << n << ": " << e.what() << '\n';
    }
  };
  test("default_disabled", [] {
    GestureEngine e;
    CHECK(run(e, 0, 2000, [](auto& f) { f.yawProxy = .4f; }) == 0);
  });
  test("four_p0_gestures", [] {
    for (int i = 0; i < 4; ++i) {
      auto p = enabled();
      for (auto& c : p.gestures) c.enabled = static_cast<int>(c.gesture) == i;
      GestureEngine e(p);
      arm(e);
      CHECK(run(e, 425, 2500, [&](auto& f) {
              if (i == 0) f.yawProxy = .35f;
              if (i == 1) f.yawProxy = -.35f;
              if (i == 2) f.mouthAspect = .5f;
              if (i == 3) f.leftEar = f.rightEar = .04f;
            }) == 1);
    }
  });
  test("sustained_does_not_repeat", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 12000, [](auto& f) { f.mouthAspect = .6f; }) == 1);
  });
  test("release_rearms", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 2000, [](auto& f) { f.mouthAspect = .6f; }) == 1);
    CHECK(run(e, 2025, 3000) == 0);
    CHECK(run(e, 3025, 4500, [](auto& f) { f.mouthAspect = .6f; }) == 1);
  });
  test("natural_blink_not_selection", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 575, [](auto& f) { f.leftEar = f.rightEar = .03f; }) == 0);
    CHECK(run(e, 600, 1600) == 0);
  });
  test("one_eye_does_not_close_both", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 2000, [](auto& f) { f.leftEar = .02f; }) == 0);
  });
  test("loss_disarms_reacquisition", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 600, [](auto& f) { f.mouthAspect = .6f; }) == 0);
    auto f = neutral(625);
    f.valid = false;
    CHECK(e.process(f).empty());
    CHECK(run(e, 650, 2300, [](auto& f) { f.mouthAspect = .6f; }) == 0);
    CHECK(run(e, 2325, 3200) == 0);
    CHECK(run(e, 3225, 4700, [](auto& f) { f.mouthAspect = .6f; }) == 1);
  });
  test("quality_nan_gap_reorder", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 2000, [](auto& f) {
            f.mouthAspect = .6f;
            f.quality = .2f;
          }) == 0);
    auto f = neutral(2025);
    f.yawProxy = std::numeric_limits<float>::quiet_NaN();
    CHECK(e.process(f).empty());
    CHECK(run(e, 2050, 3500, [](auto& f) { f.mouthAspect = .6f; }) == 0);
    CHECK(e.process(neutral(3500)).empty());
    CHECK(e.process(neutral(5000)).empty());
  });
  test("ambiguous_simultaneous_suppressed", [] {
    auto p = enabled();
    p.gestures[2].holdMs = p.gestures[0].holdMs;
    GestureEngine e(p);
    arm(e);
    CHECK(run(e, 425, 2500, [](auto& f) {
            f.mouthAspect = .6f;
            f.yawProxy = .35f;
          }) == 0);
  });
  test("jitter_cannot_accumulate_hold", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 2500,
              [](auto& f) { f.mouthAspect = (f.timestampMs / 100) % 2 ? .6f : .03f; }) == 0);
  });
  test("profile_validation", [] {
    auto p = enabled();
    p.schemaVersion = 2;
    throws([&] { validateProfile(p); });
    p = enabled();
    p.gestures[0].activationThreshold = .01f;
    throws([&] { validateProfile(p); });
    p = enabled();
    p.gestures[3].holdMs = 200;
    throws([&] { validateProfile(p); });
    p = enabled();
    p.gestures[1].gesture = Gesture::HeadLeft;
    throws([&] { validateProfile(p); });
  });
  test("calibration_rest_and_three_reps", [] {
    CalibrationEngine c;
    restCalibration(c);
    c.startCalibration("MOUTH_OPEN");
    for (int i = 0; i < 3; ++i) repetition(c, 3000 + i * 1500);
    auto r = c.finishCalibration();
    CHECK(r.accepted);
    CHECK(r.repeatability == 1);
    CHECK(r.restFalseActivationFraction == 0);
    CHECK(c.profile().gestures[2].enabled);
  });
  test("calibration_rejects_small_amplitude", [] {
    CalibrationEngine c;
    restCalibration(c);
    c.startCalibration("MOUTH_OPEN");
    for (int i = 0; i < 3; ++i) repetition(c, 3000 + i * 1500, .035f);
    CHECK(!c.finishCalibration().accepted);
  });
  test("two_sensitivity_configurations", [] {
    CalibrationEngine a, b;
    restCalibration(a);
    restCalibration(b);
    a.startCalibration("MOUTH_OPEN");
    b.startCalibration("MOUTH_OPEN");
    for (int i = 0; i < 3; ++i) {
      repetition(a, 3000 + i * 1500);
      repetition(b, 3000 + i * 1500);
    }
    CHECK(a.finishCalibration(.2f).accepted);
    CHECK(b.finishCalibration(.8f).accepted);
    CHECK(a.profile().gestures[2].activationThreshold >
          b.profile().gestures[2].activationThreshold);
  });
  test("calibration_refuses_same_direction_head_pair", [] {
    CalibrationEngine c;
    restCalibration(c);
    c.startCalibration("HEAD_LEFT");
    for (int i = 0; i < 3; ++i) repetition(c, 3000 + i * 1500, .03f, .3f);
    CHECK(c.finishCalibration().accepted);
    c.startCalibration("HEAD_RIGHT");
    for (int i = 0; i < 3; ++i) repetition(c, 9000 + i * 1500, .03f, .3f);
    CHECK(!c.finishCalibration().accepted);
  });
  test("frame_stride_channels_rotations", [] {
    std::vector<uint8_t> buf(24, 0);
    buf[0] = 255;
    FrameView f{buf.data(), buf.size(), 2, 2, 12, PixelFormat::RGB888, 0, false, 0};
    validateFrame(f);
    CHECK(sampleRgb(f, 0, 0)[0] == 1);
    f.rotationClockwise = 90;
    CHECK(sampleRgb(f, 1, 0)[0] == 1);
    f.bufferMirrored = true;
    CHECK(sampleRgb(f, 0, 0)[0] == 1);
    f.rotationClockwise = 180;
    f.bufferMirrored = false;
    CHECK(sampleRgb(f, 1, 1)[0] == 1);
    f.rotationClockwise = 270;
    CHECK(sampleRgb(f, 0, 1)[0] == 1);
    f.sizeBytes = 5;
    throws([&] { validateFrame(f); });
  });
  test("frame_invalid_and_letterbox", [] {
    std::vector<uint8_t> b(4 * 4 * 4, 255);
    FrameView f{b.data(), b.size(), 4, 4, 16, PixelFormat::RGBA8888, 0, false, 0};
    validateFrame(f);
    auto tensor = sampleTensor(f, {2, 2, 8, 0}, 8, -1);
    CHECK(tensor.size() == 192);
    CHECK(tensor[0] == -1);
    CHECK(tensor[(4 * 8 + 4) * 3] == 1);
    f.rotationClockwise = 10;
    throws([&] { validateFrame(f); });
  });
  test("anchors_decode_nms", [] {
    auto anchors = blazeFaceAnchors();
    CHECK(anchors.size() == 896);
    CHECK(std::abs(anchors[0].x - .03125f) < 1e-6);
    std::vector<Tensor> t(2);
    t[0].values.resize(896 * 16);
    t[1].values.resize(896, -80);
    t[1].values[0] = 10;
    t[1].values[1] = 9;
    for (int k = 0; k < 2; ++k) {
      t[0].values[k * 16 + 2] = 20;
      t[0].values[k * 16 + 3] = 20;
    }
    auto d = decodeDetections(t, {64, 64, 128, 0}, .6f);
    CHECK(d.size() == 1);
    CHECK(std::abs(d[0].width - 20) < 1e-6);
  });
  test("geometry_translation_scale_roll_invariant", [] {
    FaceLandmarks l;
    l.present = true;
    l.quality = .9f;
    auto& p = l.points;
    p[33] = {0, 0, 0};
    p[133] = {10, 0, 0};
    p[160] = {3, -1, 0};
    p[144] = {3, 1, 0};
    p[158] = {7, -1, 0};
    p[153] = {7, 1, 0};
    p[362] = {20, 0, 0};
    p[263] = {30, 0, 0};
    p[385] = {23, -1, 0};
    p[380] = {23, 1, 0};
    p[387] = {27, -1, 0};
    p[373] = {27, 1, 0};
    p[61] = {5, 15, 0};
    p[291] = {25, 15, 0};
    p[13] = {15, 14, 0};
    p[14] = {15, 16, 0};
    p[1] = {18, 8, 0};
    auto a = extractFeatures(l);
    CHECK(a.valid);
    for (auto& q : p) {
      auto x = q.x, y = q.y;
      q.x = 100 + 2 * (std::cos(.4f) * x - std::sin(.4f) * y);
      q.y = 70 + 2 * (std::sin(.4f) * x + std::cos(.4f) * y);
    }
    auto b = extractFeatures(l);
    CHECK(b.valid);
    CHECK(std::abs(a.yawProxy - b.yawProxy) < 1e-5);
    CHECK(std::abs(a.mouthAspect - b.mouthAspect) < 1e-5);
    CHECK(std::abs(a.leftEar - b.leftEar) < 1e-5);
  });
  test("lifecycle_without_backend", [] {
    MotionAccess e;
    std::vector<uint8_t> b(16);
    FrameView f{b.data(), b.size(), 2, 2, 8, PixelFormat::RGBA8888, 0, false, 0};
    throws([&] { e.processFrame(f); });
    e.release();
    e.release();
  });
  test("staggered_ambiguous_holds_suppressed", [] {
    auto p = enabled();
    p.gestures[0].holdMs = 200;
    p.gestures[2].holdMs = 800;
    GestureEngine e(p);
    arm(e);
    CHECK(run(e, 425, 2400, [](auto& f) {
            f.yawProxy = .4f;
            f.mouthAspect = .6f;
          }) == 0);
    CHECK(run(e, 2425, 3600) == 0);
    CHECK(run(e, 3625, 5100, [](auto& f) { f.mouthAspect = .6f; }) == 1);
  });
  test("tremor_below_threshold", [] {
    GestureEngine e(enabled());
    arm(e);
    CHECK(run(e, 425, 10000, [](auto& f) { f.yawProxy = .07f * std::sin(f.timestampMs * .1f); }) ==
          0);
  });
  test("calibration_no_reused_frames_across_holds", [] {
    CalibrationEngine c;
    restCalibration(c);
    c.startCalibration("MOUTH_OPEN");
    repetition(c, 3000);
    auto old = neutral(3000);
    old.mouthAspect = .5f;
    CHECK(!c.captureCalibrationSample(old));
    CHECK(!c.finishCalibration().accepted);
  });
  test("calibration_detects_cross_gesture_overlap", [] {
    CalibrationEngine c;
    restCalibration(c);
    c.startCalibration("HEAD_LEFT");
    for (int i = 0; i < 3; ++i) repetition(c, 3000 + i * 1500, .03f, .4f);
    CHECK(c.finishCalibration().accepted);
    c.startCalibration("MOUTH_OPEN");
    for (int i = 0; i < 3; ++i) repetition(c, 9000 + i * 1500, .6f, .4f);
    CHECK(!c.finishCalibration().accepted);
    c.setGestureEnabled(Gesture::HeadLeft, false);
    c.startCalibration("MOUTH_OPEN");
    for (int i = 0; i < 3; ++i) repetition(c, 15000 + i * 1500, .6f, .4f);
    CHECK(c.finishCalibration().accepted);
  });
  std::cout << "RESULT " << passed << " passed, " << failed << " failed\n";
  return failed ? 1 : 0;
}
