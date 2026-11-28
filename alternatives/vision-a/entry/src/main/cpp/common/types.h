#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace motionaccess {
enum class Gesture { HeadLeft, HeadRight, MouthOpen, EyesClosed };
constexpr size_t kGestureCount = 4;
const char* gestureName(Gesture gesture);
Gesture parseGesture(const std::string& name);

enum class PixelFormat { RGB888, RGBA8888, BGRA8888 };
// Borrowed buffer. Valid until synchronous processFrame returns. No retained pixels.
struct FrameView {
  const uint8_t* data = nullptr;
  size_t sizeBytes = 0;
  int width = 0, height = 0;
  size_t rowStrideBytes = 0;
  PixelFormat format = PixelFormat::RGBA8888;
  int rotationClockwise = 0;    // 0,90,180,270 applied to make the buffer upright
  bool bufferMirrored = false;  // reverse horizontal mirror AFTER rotation
  int64_t timestampMs = 0;      // monotonic elapsed ms, same clock for all calls
};
struct Point3 {
  float x = 0, y = 0, z = 0;
};
struct FaceLandmarks {
  std::array<Point3, 468> points{};  // upright unmirrored PIXELS; z in equivalent x pixels
  bool present = false;
  float quality = 0;  // face-presence score; not a clinical quality measure
  int64_t timestampMs = 0;
};
struct Features {
  float yawProxy = 0;  // dimensionless geometry, NOT degrees or screen displacement
  float mouthAspect = 0;
  float leftEar = 0, rightEar = 0;
  float quality = 0;
  bool valid = false;
  int64_t timestampMs = 0;
};
float featureValue(const Features& features, Gesture gesture);
Features extractFeatures(const FaceLandmarks& landmarks);
struct GestureConfig {
  Gesture gesture = Gesture::HeadLeft;
  bool enabled = false;  // explicitly enable after individual calibration
  float baseline = 0;
  float activationThreshold = 0.15f;  // positive magnitude of polarity*(raw-baseline)
  float releaseThreshold = 0.07f;
  int64_t holdMs = 350, cooldownMs = 800;
  int polarity = 1;
  float minQuality = 0.75f;
};
struct CalibrationProfile {
  int schemaVersion = 1;
  std::string profileId = "uncalibrated";
  std::array<GestureConfig, kGestureCount> gestures;
};
CalibrationProfile defaultProfile();
void validateProfile(const CalibrationProfile& profile);
struct GestureEvent {
  int schemaVersion = 1;
  Gesture gesture = Gesture::HeadLeft;
  float confidence = 0;  // quality * clamped activation margin, not calibrated probability
  int64_t durationMs = 0, timestampMs = 0;
};
std::string eventJson(const GestureEvent& event);
}  // namespace motionaccess
