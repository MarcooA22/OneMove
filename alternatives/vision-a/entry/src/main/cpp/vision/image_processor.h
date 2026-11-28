#pragma once
#include <array>

#include "common/types.h"
namespace motionaccess {
struct Roi {
  float cx = 0, cy = 0, side = 0, angle = 0;
};
void validateFrame(const FrameView& frame);
std::array<int, 2> uprightSize(const FrameView& frame);
std::array<float, 3> sampleRgb(const FrameView& frame, float uprightX, float uprightY);
std::vector<float> sampleTensor(const FrameView& frame, const Roi& roi, int size, float minimum);
Point3 projectPoint(const Roi& roi, float x, float y, float z, int modelSize);
}  // namespace motionaccess
