#include "vision/vision_pipeline.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
namespace motionaccess {
namespace {
float sigmoid(float x) {
  x = std::clamp(x, -80.f, 80.f);
  return 1.f / (1.f + std::exp(-x));
}
float iou(const Detection& a, const Detection& b) {
  float w = std::max(0.f, std::min(a.x + a.width, b.x + b.width) - std::max(a.x, b.x));
  float h = std::max(0.f, std::min(a.y + a.height, b.y + b.height) - std::max(a.y, b.y));
  float intersect = w * h;
  float uni = a.width * a.height + b.width * b.height - intersect;
  return uni > 0 ? intersect / uni : 0;
}
Roi detectionRoi(const Detection& d) {
  const auto& a = d.keypoints[0];
  const auto& b = d.keypoints[1];
  return {d.x + d.width * .5f, d.y + d.height * .5f, std::max(d.width, d.height) * 1.5f,
          std::atan2(b.y - a.y, b.x - a.x)};
}
Roi trackingRoi(const FaceLandmarks& l) {
  float xmin = 1e9, ymin = 1e9, xmax = -1e9, ymax = -1e9;
  for (const auto& p : l.points) {
    xmin = std::min(xmin, p.x);
    ymin = std::min(ymin, p.y);
    xmax = std::max(xmax, p.x);
    ymax = std::max(ymax, p.y);
  }
  auto a = l.points[33], b = l.points[263];
  return {(xmin + xmax) * .5f, (ymin + ymax) * .5f, std::max(xmax - xmin, ymax - ymin) * 1.5f,
          std::atan2(b.y - a.y, b.x - a.x)};
}
}  // namespace
std::vector<Point3> blazeFaceAnchors() {
  // Fixed-size anchors: 2 at each stride-8 cell and 6 at each stride-16 cell.
  std::vector<Point3> result;
  result.reserve(896);
  for (int layer = 0; layer < 2; ++layer) {
    int grid = layer == 0 ? 16 : 8, repetitions = layer == 0 ? 2 : 6;
    for (int y = 0; y < grid; ++y)
      for (int x = 0; x < grid; ++x)
        for (int k = 0; k < repetitions; ++k)
          result.push_back({(x + .5f) / grid, (y + .5f) / grid, 0});
  }
  return result;
}
std::vector<Detection> decodeDetections(const std::vector<Tensor>& outputs, const Roi& letterbox,
                                        float threshold) {
  const std::vector<float>* boxes = nullptr;
  const std::vector<float>* scores = nullptr;
  for (const auto& t : outputs) {
    if (t.values.size() == 896 * 16)
      boxes = &t.values;
    else if (t.values.size() == 896)
      scores = &t.values;
  }
  if (!boxes || !scores) throw std::runtime_error("BlazeFace expected 896x16 boxes and 896 scores");
  auto anchors = blazeFaceAnchors();
  std::vector<Detection> dets;
  for (size_t i = 0; i < 896; ++i) {
    if (!std::isfinite((*scores)[i])) continue;
    float score = sigmoid((*scores)[i]);
    if (score < threshold) continue;
    const auto* p = boxes->data() + i * 16;
    bool finite = true;
    for (int j = 0; j < 16; ++j) finite = finite && std::isfinite(p[j]);
    if (!finite) continue;
    const float cx = p[0] / 128 + anchors[i].x, cy = p[1] / 128 + anchors[i].y, w = p[2] / 128,
                h = p[3] / 128;
    if (w <= 0 || h <= 0) continue;
    auto center = projectPoint(letterbox, cx * 128, cy * 128, 0, 128);
    Detection d;
    d.x = center.x - w * letterbox.side * .5f;
    d.y = center.y - h * letterbox.side * .5f;
    d.width = w * letterbox.side;
    d.height = h * letterbox.side;
    d.score = score;
    for (size_t k = 0; k < 6; ++k)
      d.keypoints[k] = projectPoint(letterbox, p[4 + 2 * k] + anchors[i].x * 128,
                                    p[5 + 2 * k] + anchors[i].y * 128, 0, 128);
    dets.push_back(d);
  }
  std::sort(dets.begin(), dets.end(),
            [](const auto& a, const auto& b) { return a.score > b.score; });
  std::vector<Detection> selected;
  // Greedy NMS. Deliberate simpler alternative to MediaPipe's weighted NMS.
  for (const auto& d : dets) {
    bool overlap = false;
    for (const auto& s : selected)
      if (iou(d, s) > .3f) {
        overlap = true;
        break;
      }
    if (!overlap) selected.push_back(d);
  }
  return selected;
}
void VisionPipeline::initialize(const std::string& d, const std::string& l, VisionOptions o) {
  release();
  if (!std::isfinite(o.detectionThreshold) || !std::isfinite(o.presenceThreshold) ||
      o.detectionThreshold <= 0 || o.detectionThreshold >= 1 || o.presenceThreshold <= 0 ||
      o.presenceThreshold >= 1 || o.redetectMs < 50 || o.redetectMs > 2000)
    throw std::invalid_argument("invalid vision options");
  options_ = o;
  try {
    detector_.load(d, 128, o.threads);
    landmarker_.load(l, 192, o.threads);
    loaded_ = true;
  } catch (...) {
    release();
    throw;
  }
}
void VisionPipeline::reset() {
  tracked_ = false;
  lastDetection_ = lastFrame_ = -1;
  roi_ = {};
  width_ = height_ = 0;
}
void VisionPipeline::release() {
  detector_.release();
  landmarker_.release();
  loaded_ = false;
  reset();
}
VisionResult VisionPipeline::processFrame(const FrameView& f) {
  if (!loaded_) throw std::logic_error("initialize models first");
  validateFrame(f);
  if (lastFrame_ >= 0 && f.timestampMs <= lastFrame_) {
    reset();
    throw std::invalid_argument("timestamps must increase");
  }
  auto dim = uprightSize(f);
  if ((lastFrame_ >= 0 && f.timestampMs - lastFrame_ > 250) || width_ != dim[0] ||
      height_ != dim[1] || rotation_ != f.rotationClockwise || mirrored_ != f.bufferMirrored)
    reset();
  lastFrame_ = f.timestampMs;
  width_ = dim[0];
  height_ = dim[1];
  rotation_ = f.rotationClockwise;
  mirrored_ = f.bufferMirrored;
  const auto started = std::chrono::steady_clock::now();
  VisionResult result;
  result.landmarks.timestampMs = f.timestampMs;
  auto finish = [&]() {
    result.totalMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
            .count();
    return result;
  };
  try {
    if (!tracked_ || lastDetection_ < 0 || f.timestampMs - lastDetection_ >= options_.redetectMs) {
      const Roi letterbox{dim[0] * .5f, dim[1] * .5f, static_cast<float>(std::max(dim[0], dim[1])),
                          0};
      auto detections = decodeDetections(detector_.predict(sampleTensor(f, letterbox, 128, -1)),
                                         letterbox, options_.detectionThreshold);
      result.detectorRan = true;
      lastDetection_ = f.timestampMs;
      // Require one detection. Multiple faces suspend commands rather than selecting by score.
      if (detections.size() != 1) {
        tracked_ = false;
        return finish();
      }
      roi_ = detectionRoi(detections[0]);
    }
    if (roi_.side < 12 || roi_.side > 2.5f * std::max(dim[0], dim[1])) {
      tracked_ = false;
      return finish();
    }
    auto tensors = landmarker_.predict(sampleTensor(f, roi_, 192, 0));
    const std::vector<float>* points = nullptr;
    const std::vector<float>* flag = nullptr;
    for (const auto& t : tensors) {
      if (t.values.size() == 468 * 3)
        points = &t.values;
      else if (t.values.size() == 1)
        flag = &t.values;
    }
    if (!points || !flag)
      throw std::runtime_error("Face Landmark expected 1404 coordinates and one presence logit");
    const float presence = std::isfinite((*flag)[0]) ? sigmoid((*flag)[0]) : 0;
    if (presence < options_.presenceThreshold) {
      tracked_ = false;
      return finish();
    }
    result.landmarks.present = true;
    result.landmarks.quality = presence;
    for (size_t i = 0; i < 468; ++i) {
      const float* p = points->data() + 3 * i;
      if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) {
        result.landmarks.present = false;
        tracked_ = false;
        return finish();
      }
      result.landmarks.points[i] = projectPoint(roi_, p[0], p[1], p[2], 192);
    }
    // Gating excludes mostly offscreen crops and degenerate geometry.
    int inBounds = 0;
    for (const auto& p : result.landmarks.points)
      if (p.x >= 0 && p.x < dim[0] && p.y >= 0 && p.y < dim[1]) ++inBounds;
    if (inBounds < 445 || !extractFeatures(result.landmarks).valid) {
      result.landmarks.present = false;
      tracked_ = false;
      return finish();
    }
    tracked_ = true;
    roi_ = trackingRoi(result.landmarks);
    return finish();
  } catch (...) {
    tracked_ = false;
    throw;
  }
}
}  // namespace motionaccess
