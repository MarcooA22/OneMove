#include "calibration/calibration_engine.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace motionaccess {
namespace {
float quantile(std::vector<float> v, float q) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  return v[static_cast<size_t>((v.size() - 1) * q)];
}
std::vector<float> values(const std::vector<Features>& samples, Gesture g) {
  std::vector<float> v;
  for (const auto& f : samples) v.push_back(featureValue(f, g));
  return v;
}
}  // namespace
void CalibrationEngine::startCalibration(const std::string& name) {
  restMode_ = name == "REST";
  if (!restMode_) {
    gesture_ = parseGesture(name);
    if (rest_.empty()) throw std::logic_error("calibrate REST first");
  }
  active_ = true;
  samples_.clear();
  repetitions_.clear();
  lastCapture_ = -1;
}
bool CalibrationEngine::captureCalibrationSample(const Features& f) {
  if (!active_ || !f.valid || !std::isfinite(f.quality) || f.quality < .75f) return false;
  for (size_t i = 0; i < kGestureCount; ++i)
    if (!std::isfinite(featureValue(f, static_cast<Gesture>(i)))) return false;
  if (f.timestampMs < 0 || (lastCapture_ >= 0 && f.timestampMs <= lastCapture_)) return false;
  if (samples_.size() >= 3000) return false;
  samples_.push_back(f);
  lastCapture_ = f.timestampMs;
  return true;
}
bool CalibrationEngine::markRepetition() {
  if (!active_ || restMode_ || samples_.size() < 5 ||
      samples_.back().timestampMs - samples_.front().timestampMs < 300 || repetitions_.size() >= 20)
    return false;
  for (size_t i = 1; i < samples_.size(); ++i)
    if (samples_[i].timestampMs - samples_[i - 1].timestampMs > 250) return false;
  repetitions_.push_back(samples_);
  samples_.clear();
  return true;
}
void CalibrationEngine::setProfile(const CalibrationProfile& p) {
  validateProfile(p);
  profile_ = p;
  active_ = false;
  rest_.clear();
  samples_.clear();
  repetitions_.clear();
}
void CalibrationEngine::setGestureEnabled(Gesture gesture, bool enabled) {
  (void)gestureName(gesture);
  for (auto& c : profile_.gestures)
    if (c.gesture == gesture) c.enabled = enabled;
  cancelCalibration();
}
CalibrationReport CalibrationEngine::finishCalibration(float sensitivity) {
  CalibrationReport report;
  if (!active_) {
    report.message = "no active calibration";
    return report;
  }
  if (!std::isfinite(sensitivity) || sensitivity < 0 || sensitivity > 1)
    throw std::invalid_argument("sensitivity must be in [0,1]");
  if (restMode_) {
    if (samples_.size() < 30 || samples_.back().timestampMs - samples_.front().timestampMs < 2000) {
      report.message = "REST needs >=30 quality frames over >=2 seconds";
      return report;
    }
    for (size_t i = 1; i < samples_.size(); ++i)
      if (samples_[i].timestampMs - samples_[i - 1].timestampMs > 250) {
        report.message = "REST contains tracking/capture gaps; repeat continuously";
        return report;
      }
    rest_ = samples_;
    active_ = false;
    for (auto& c : profile_.gestures) {
      c.baseline = quantile(values(rest_, c.gesture), .5f);
      c.enabled = false;
    }
    report.accepted = true;
    report.message = "REST recorded; gestures disabled until individually calibrated";
    return report;
  }
  report.repetitions = static_cast<int>(repetitions_.size());
  if (repetitions_.size() < 3) {
    report.message = "record >=3 separate holds using markRepetition";
    return report;
  }
  auto config =
      profile_.gestures[static_cast<size_t>(gesture_)];  // profiles are canonicalized below
  for (const auto& c : profile_.gestures)
    if (c.gesture == gesture_) config = c;
  const float baseline = quantile(values(rest_, gesture_), .5f);
  std::vector<float> peaks;
  for (const auto& rep : repetitions_)
    peaks.push_back(quantile(values(rep, gesture_), .5f) - baseline);
  const int polarity = quantile(peaks, .5f) >= 0 ? 1 : -1;
  if ((gesture_ == Gesture::EyesClosed && polarity != -1) ||
      (gesture_ == Gesture::MouthOpen && polarity != 1)) {
    report.message = "movement direction does not match gesture; retry";
    return report;
  }
  for (auto& x : peaks) x *= polarity;
  std::vector<float> noise;
  for (float x : values(rest_, gesture_)) noise.push_back(polarity * (x - baseline));
  const float noise95 = std::max(0.f, quantile(noise, .95f));
  const float active25 = quantile(peaks, .25f);
  const float gap = active25 - noise95;
  report.amplitude = quantile(peaks, .5f);
  report.variability = quantile(peaks, .90f) - quantile(peaks, .10f);
  if (gap < .02f || report.variability > report.amplitude) {
    report.message = "movement overlaps rest/noise or is inconsistent; leave disabled";
    return report;
  }
  config.baseline = baseline;
  config.polarity = polarity;
  config.activationThreshold = noise95 + (0.75f - 0.4f * sensitivity) * gap;
  config.releaseThreshold = noise95 + .2f * gap;
  config.enabled = true;
  std::vector<float> durations, speeds;
  for (const auto& rep : repetitions_) {
    auto duration = static_cast<float>(rep.back().timestampMs - rep.front().timestampMs);
    durations.push_back(duration);
    float speed = 0;
    for (size_t i = 1; i < rep.size(); ++i)
      speed = std::max(
          speed, std::abs(featureValue(rep[i], gesture_) - featureValue(rep[i - 1], gesture_)) *
                     1000.f / (rep[i].timestampMs - rep[i - 1].timestampMs));
    speeds.push_back(speed);
  }
  report.medianHoldMs = quantile(durations, .5f);
  report.medianSpeedPerSecond = quantile(speeds, .5f);
  if (gesture_ == Gesture::EyesClosed && quantile(durations, 0) < 650) {
    report.message = "eye closure holds need >=650ms; do not shorten into natural blink range";
    return report;
  }
  config.holdMs = static_cast<int64_t>(std::clamp(
      quantile(durations, 0) * .55f, gesture_ == Gesture::EyesClosed ? 650.f : 200.f, 2000.f));
  // Evaluate cross-gesture amplitude conflicts on the actual demonstration samples.
  for (const auto& other : profile_.gestures)
    if (other.enabled && other.gesture != gesture_) {
      size_t conflicts = 0;
      for (const auto& rep : repetitions_) {
        size_t crossed = 0;
        for (const auto& f : rep)
          if (other.polarity * (featureValue(f, other.gesture) - other.baseline) >=
              other.activationThreshold)
            ++crossed;
        if (crossed * 2 >= rep.size()) ++conflicts;
      }
      if (conflicts * 2 >= repetitions_.size()) {
        report.message = std::string("overlaps enabled ") + gestureName(other.gesture) +
                         "; disable one or repeat a more distinct motion";
        return report;
      }
    }
  if (gesture_ == Gesture::HeadLeft || gesture_ == Gesture::HeadRight) {
    const auto other = gesture_ == Gesture::HeadLeft ? Gesture::HeadRight : Gesture::HeadLeft;
    for (const auto& c : profile_.gestures)
      if (c.gesture == other && c.enabled && c.polarity == polarity) {
        report.message =
            "HEAD_LEFT and HEAD_RIGHT overlap; disable one or repeat opposite direction";
        return report;
      }
  }
  int falseCount = 0, repeated = 0;
  for (float x : noise)
    if (x >= config.activationThreshold) ++falseCount;
  for (float x : peaks)
    if (x >= config.activationThreshold) ++repeated;
  report.restFalseActivationFraction = static_cast<float>(falseCount) / noise.size();
  report.repeatability = static_cast<float>(repeated) / peaks.size();
  if (report.restFalseActivationFraction > .1f || report.repeatability < .8f) {
    report.message = "failed rest/repetition amplitude check";
    return report;
  }
  for (auto& c : profile_.gestures)
    if (c.gesture == gesture_) c = config;
  profile_.profileId = "personalized-local";
  validateProfile(profile_);
  active_ = false;
  report.accepted = true;
  report.message = "accepted amplitudes; validate temporal events on new rest and movement trials";
  return report;
}
}  // namespace motionaccess
