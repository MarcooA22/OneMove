#include "gestures/gesture_engine.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace motionaccess {
namespace {
float distance(const Point3& a, const Point3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
float ear(const std::array<Point3, 468>& p, std::array<int, 6> i) {
  const float w = distance(p[i[0]], p[i[3]]);
  if (w < 2) return -1;
  return (distance(p[i[1]], p[i[5]]) + distance(p[i[2]], p[i[4]])) / (2 * w);
}
}  // namespace
const char* gestureName(Gesture g) {
  switch (g) {
    case Gesture::HeadLeft:
      return "HEAD_LEFT";
    case Gesture::HeadRight:
      return "HEAD_RIGHT";
    case Gesture::MouthOpen:
      return "MOUTH_OPEN";
    case Gesture::EyesClosed:
      return "EYES_CLOSED";
  }
  throw std::invalid_argument("unknown gesture");
}
Gesture parseGesture(const std::string& n) {
  for (size_t i = 0; i < kGestureCount; ++i)
    if (n == gestureName(static_cast<Gesture>(i))) return static_cast<Gesture>(i);
  throw std::invalid_argument("unsupported gesture: " + n);
}
float featureValue(const Features& f, Gesture g) {
  switch (g) {
    case Gesture::HeadLeft:
    case Gesture::HeadRight:
      return f.yawProxy;
    case Gesture::MouthOpen:
      return f.mouthAspect;
    case Gesture::EyesClosed:
      return std::max(f.leftEar, f.rightEar);
  }
  throw std::invalid_argument("invalid gesture");
}
Features extractFeatures(const FaceLandmarks& l) {
  Features f;
  f.timestampMs = l.timestampMs;
  f.quality = l.quality;
  if (!l.present || !std::isfinite(l.quality) || l.quality < 0 || l.quality > 1) return f;
  for (const auto& p : l.points)
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return f;
  const auto& p = l.points;
  f.leftEar = ear(p, {33, 160, 158, 133, 153, 144});
  f.rightEar = ear(p, {362, 385, 387, 263, 373, 380});
  const float mouthWidth = distance(p[61], p[291]);
  const float eyeWidth = distance(p[33], p[263]);
  if (f.leftEar < 0 || f.rightEar < 0 || mouthWidth < 3 || eyeWidth < 10) return f;
  f.mouthAspect = distance(p[13], p[14]) / mouthWidth;
  const float midx = (p[33].x + p[263].x) * 0.5f, midy = (p[33].y + p[263].y) * 0.5f;
  f.yawProxy = ((p[1].x - midx) * (p[263].x - p[33].x) + (p[1].y - midy) * (p[263].y - p[33].y)) /
               (eyeWidth * eyeWidth);
  f.valid =
      std::abs(f.yawProxy) < 1.5f && f.mouthAspect < 2 && f.leftEar < 1.5f && f.rightEar < 1.5f;
  return f;
}
CalibrationProfile defaultProfile() {
  CalibrationProfile p;
  for (size_t i = 0; i < kGestureCount; ++i) p.gestures[i].gesture = static_cast<Gesture>(i);
  p.gestures[0].polarity = 1;
  p.gestures[1].polarity = -1;
  p.gestures[2].baseline = 0.03f;
  p.gestures[2].activationThreshold = .20f;
  p.gestures[2].releaseThreshold = .10f;
  p.gestures[3].baseline = .28f;
  p.gestures[3].polarity = -1;
  p.gestures[3].holdMs = 650;
  p.gestures[3].activationThreshold = .16f;
  p.gestures[3].releaseThreshold = .09f;
  return p;
}
void validateProfile(const CalibrationProfile& p) {
  if (p.schemaVersion != 1 || p.profileId.empty() || p.profileId.size() > 256)
    throw std::invalid_argument("invalid profile identity/version");
  std::array<bool, kGestureCount> seen{};
  for (const auto& c : p.gestures) {
    const auto index = static_cast<size_t>(c.gesture);
    if (index >= kGestureCount || seen[index])
      throw std::invalid_argument("duplicate/invalid gesture");
    seen[index] = true;
    if (!std::isfinite(c.baseline) || !std::isfinite(c.activationThreshold) ||
        !std::isfinite(c.releaseThreshold) || !std::isfinite(c.minQuality) ||
        c.activationThreshold <= c.releaseThreshold || c.releaseThreshold < 0 ||
        (c.polarity != 1 && c.polarity != -1) || c.minQuality < 0 || c.minQuality > 1 ||
        c.holdMs < 80 || c.holdMs > 10000 || c.cooldownMs < 0 || c.cooldownMs > 60000 ||
        (c.gesture == Gesture::EyesClosed && c.holdMs < 500))
      throw std::invalid_argument("invalid gesture thresholds/timing");
  }
}
std::string eventJson(const GestureEvent& e) {
  std::ostringstream s;
  s << std::fixed << std::setprecision(4) << "{\"schemaVersion\":1,\"gesture\":\""
    << gestureName(e.gesture) << "\",\"confidence\":" << e.confidence
    << ",\"durationMs\":" << e.durationMs << ",\"timestampMs\":" << e.timestampMs << "}";
  return s.str();
}
float TemporalFilter::update(float v, int64_t t) {
  window_.push_back(v);
  if (window_.size() > 3) window_.pop_front();
  auto sorted = window_;
  std::sort(sorted.begin(), sorted.end());
  float median = sorted[sorted.size() / 2];
  if (last_ < 0)
    ema_ = median;
  else {
    float alpha = 1 - std::exp(-static_cast<float>(t - last_) / 65.f);
    ema_ += alpha * (median - ema_);
  }
  last_ = t;
  return ema_;
}
void TemporalFilter::reset() {
  window_.clear();
  last_ = -1;
  ema_ = 0;
}
GestureEngine::GestureEngine(CalibrationProfile p) { setProfile(p); }
void GestureEngine::reset() {
  tracks_ = {};
  lastTimestamp_ = -1;
}
void GestureEngine::setProfile(const CalibrationProfile& p) {
  validateProfile(p);
  profile_ = p;
  reset();
}
void GestureEngine::setGestureEnabled(Gesture g, bool enabled) {
  (void)gestureName(g);
  for (auto& c : profile_.gestures)
    if (c.gesture == g) c.enabled = enabled;
  reset();
}
std::vector<GestureEvent> GestureEngine::process(const Features& f) {
  std::vector<GestureEvent> events;
  const auto t = f.timestampMs;
  // Reject reordered timestamps, huge discontinuities and invalid data. Disarm on loss.
  if (t < 0 || (lastTimestamp_ >= 0 && t <= lastTimestamp_)) {
    reset();
    return events;
  }
  if (lastTimestamp_ >= 0 && t - lastTimestamp_ > 250) reset();
  lastTimestamp_ = t;
  bool finite = std::isfinite(f.yawProxy) && std::isfinite(f.mouthAspect) &&
                std::isfinite(f.leftEar) && std::isfinite(f.rightEar) && std::isfinite(f.quality);
  std::array<bool, kGestureCount> above{};
  size_t activeCount = 0;
  for (size_t i = 0; i < kGestureCount; ++i) {
    auto& r = tracks_[i];
    const auto& c = profile_.gestures[i];
    if (!c.enabled || !f.valid || !finite || f.quality < c.minQuality || f.quality > 1) {
      r = Track{};
      continue;
    }
    const float value = r.filter.update(c.polarity * (featureValue(f, c.gesture) - c.baseline), t);
    above[i] = value >= c.activationThreshold;
    if (above[i]) ++activeCount;
    if (value <= c.releaseThreshold) {
      if (r.releasedAt < 0) r.releasedAt = t;
      if (t - r.releasedAt >= 120 && (r.eventAt < 0 || t - r.eventAt >= c.cooldownMs)) {
        r.armed = true;
        r.state = GestureState::Idle;
        r.candidateAt = -1;
      }
    } else
      r.releasedAt = -1;
    if (!r.armed) {
      if (r.state == GestureState::Confirmed) r.state = GestureState::Cooldown;
      continue;
    }
    if (value >= c.activationThreshold) {
      if (r.state == GestureState::Idle) {
        r.state = GestureState::Candidate;
        r.candidateAt = t;
      }
      if (r.state == GestureState::Candidate && t - r.candidateAt >= c.holdMs) {
        const float margin = std::clamp(value / c.activationThreshold, 0.f, 1.f);
        events.push_back(
            {1, c.gesture, std::clamp(f.quality * margin, 0.f, 1.f), t - r.candidateAt, t});
        r.eventAt = t;
        r.state = GestureState::Confirmed;
        r.armed = false;
        r.releasedAt = -1;
      }
    } else if (value <= c.releaseThreshold) {
      r.state = GestureState::Idle;
      r.candidateAt = -1;
    }
    // Hysteresis band preserves candidate only; its timer must not count band time.
    else if (r.state == GestureState::Candidate) {
      r.state = GestureState::Idle;
      r.candidateAt = -1;
    }
  }
  // Reject overlapping activations even when their hold timers differ.
  if (activeCount > 1) {
    events.clear();
    for (size_t i = 0; i < kGestureCount; ++i)
      if (above[i]) {
        tracks_[i].armed = false;
        tracks_[i].state = GestureState::Cooldown;
        tracks_[i].eventAt = t;
        tracks_[i].releasedAt = -1;
        tracks_[i].candidateAt = -1;
      }
  }
  return events;
}
}  // namespace motionaccess
