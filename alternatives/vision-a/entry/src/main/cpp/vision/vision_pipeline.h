#pragma once
#include "vision/image_processor.h"
#include "vision/native_model.h"
namespace motionaccess {
struct VisionOptions {
  int threads = 2;
  float detectionThreshold = .65f;
  float presenceThreshold = .75f;
  int64_t redetectMs = 500;
};
struct VisionResult {
  FaceLandmarks landmarks;
  double totalMs = 0;
  bool detectorRan = false;
};
struct Detection {
  float x = 0, y = 0, width = 0, height = 0, score = 0;
  std::array<Point3, 6> keypoints{};
};
std::vector<Point3> blazeFaceAnchors();
std::vector<Detection> decodeDetections(const std::vector<Tensor>& outputs, const Roi& letterbox,
                                        float threshold);
class VisionPipeline {
 public:
  void initialize(const std::string& detectorPath, const std::string& landmarkPath,
                  VisionOptions options = {});
  VisionResult processFrame(const FrameView& frame);
  void reset();
  void release();

 private:
  NativeModel detector_, landmarker_;
  VisionOptions options_;
  Roi roi_;
  bool loaded_ = false, tracked_ = false;
  int64_t lastDetection_ = -1, lastFrame_ = -1;
  int width_ = 0, height_ = 0, rotation_ = 0;
  bool mirrored_ = false;
};
}  // namespace motionaccess
