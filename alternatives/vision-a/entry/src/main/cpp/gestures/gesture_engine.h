#pragma once
#include <deque>
#include <optional>

#include "common/types.h"

namespace motionaccess {
class TemporalFilter {
 public:
  float update(float value, int64_t timestampMs);
  void reset();

 private:
  std::deque<float> window_;
  float ema_ = 0;
  int64_t last_ = -1;
};
enum class GestureState { Idle, Candidate, Confirmed, Cooldown };
class GestureEngine {
 public:
  explicit GestureEngine(CalibrationProfile profile = defaultProfile());
  std::vector<GestureEvent> process(const Features& features);
  void setProfile(const CalibrationProfile& profile);
  const CalibrationProfile& profile() const { return profile_; }
  void setGestureEnabled(Gesture gesture, bool enabled);
  void reset();

 private:
  struct Track {
    GestureState state = GestureState::Idle;
    TemporalFilter filter;
    bool armed = false;
    int64_t candidateAt = -1, releasedAt = -1, eventAt = -1;
  };
  CalibrationProfile profile_;
  std::array<Track, kGestureCount> tracks_;
  int64_t lastTimestamp_ = -1;
};
}  // namespace motionaccess
