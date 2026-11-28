#pragma once
#include <optional>
#include <utility>

#include "common/types.h"
namespace motionaccess {
struct CalibrationReport {
  bool accepted = false;
  std::string message;
  float restFalseActivationFraction = 0, repeatability = 0, amplitude = 0, variability = 0;
  float medianHoldMs = 0, medianSpeedPerSecond = 0;
  int repetitions = 0;
};
class CalibrationEngine {
 public:
  explicit CalibrationEngine(CalibrationProfile p = defaultProfile()) : profile_(std::move(p)) {}
  void startCalibration(const std::string& gesture);  // REST then each available P0 gesture
  bool captureCalibrationSample(const Features& sample);
  bool markRepetition();  // call after one demonstrated hold; >=3 repetitions required
  CalibrationReport finishCalibration(float sensitivity = 0.5f);
  const CalibrationProfile& profile() const { return profile_; }
  void setProfile(const CalibrationProfile& profile);
  void setGestureEnabled(Gesture gesture, bool enabled);
  bool active() const { return active_; }
  void cancelCalibration() {
    active_ = false;
    samples_.clear();
    repetitions_.clear();
  }

 private:
  CalibrationProfile profile_;
  bool active_ = false, restMode_ = false;
  Gesture gesture_ = Gesture::HeadLeft;
  int64_t lastCapture_ = -1;
  std::vector<Features> rest_, samples_;
  std::vector<std::vector<Features>> repetitions_;
};
}  // namespace motionaccess
