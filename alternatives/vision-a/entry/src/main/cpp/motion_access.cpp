#include "motion_access.h"

#include <stdexcept>
namespace motionaccess {
void MotionAccess::initialize(const std::string& d, const std::string& l, VisionOptions o) {
  release();
  vision_.initialize(d, l, o);
  initialized_ = true;
}
FrameResult MotionAccess::processFrame(const FrameView& f) {
  if (!initialized_) throw std::logic_error("initialize first");
  FrameResult result;
  try {
    result.vision = vision_.processFrame(f);
    latest_ = result.features = extractFeatures(result.vision.landmarks);
    if (calibration_.active())
      gestures_.reset();
    else
      result.events = gestures_.process(latest_);
  } catch (...) {
    latest_ = {};
    gestures_.reset();
    vision_.reset();
    throw;
  }
  return result;
}
void MotionAccess::startCalibration(const std::string& g) {
  calibration_.startCalibration(g);
  gestures_.reset();
  latest_ = {};
}
bool MotionAccess::captureCalibrationSample() {
  return calibration_.captureCalibrationSample(latest_);
}
bool MotionAccess::markCalibrationRepetition() { return calibration_.markRepetition(); }
CalibrationReport MotionAccess::finishCalibration(float s) {
  auto r = calibration_.finishCalibration(s);
  if (r.accepted) gestures_.setProfile(calibration_.profile());
  return r;
}
void MotionAccess::setCalibrationProfile(const CalibrationProfile& p) {
  validateProfile(p);
  calibration_.setProfile(p);
  gestures_.setProfile(p);
  latest_ = {};
}
void MotionAccess::setGestureEnabled(Gesture g, bool e) {
  calibration_.setGestureEnabled(g, e);
  gestures_.setGestureEnabled(g, e);
  latest_ = {};
}
void MotionAccess::reset() {
  vision_.reset();
  gestures_.reset();
  calibration_.cancelCalibration();
  latest_ = {};
}
void MotionAccess::release() {
  vision_.release();
  gestures_.reset();
  calibration_.setProfile(defaultProfile());
  gestures_.setProfile(defaultProfile());
  latest_ = {};
  initialized_ = false;
}
}  // namespace motionaccess
