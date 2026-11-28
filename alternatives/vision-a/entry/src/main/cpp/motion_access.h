#pragma once
#include "calibration/calibration_engine.h"
#include "gestures/gesture_engine.h"
#include "vision/vision_pipeline.h"
namespace motionaccess {
struct FrameResult {
  VisionResult vision;
  Features features;
  std::vector<GestureEvent> events;
};
// One instance, one serial worker. Bridge must serialize EVERY method, including release.
class MotionAccess {
 public:
  void initialize(const std::string& detectorPath, const std::string& landmarkPath,
                  VisionOptions options = {});
  FrameResult processFrame(const FrameView& frame);
  void startCalibration(const std::string& gesture);
  bool captureCalibrationSample();
  bool markCalibrationRepetition();
  CalibrationReport finishCalibration(float sensitivity = .5f);
  const CalibrationProfile& getCalibrationProfile() const { return gestures_.profile(); }
  void setCalibrationProfile(const CalibrationProfile& profile);
  void setGestureEnabled(Gesture gesture, bool enabled);
  void reset();
  void release();

 private:
  VisionPipeline vision_;
  GestureEngine gestures_;
  CalibrationEngine calibration_;
  Features latest_;
  bool initialized_ = false;
};
}  // namespace motionaccess
