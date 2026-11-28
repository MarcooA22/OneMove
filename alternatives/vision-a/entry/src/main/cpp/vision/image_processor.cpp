#include "vision/image_processor.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace motionaccess {
void validateFrame(const FrameView& f) {
  if (!f.data || f.width < 2 || f.height < 2 || f.width > 8192 || f.height > 8192 ||
      f.timestampMs < 0)
    throw std::invalid_argument("invalid frame dimensions, buffer or timestamp");
  if (f.rotationClockwise != 0 && f.rotationClockwise != 90 && f.rotationClockwise != 180 &&
      f.rotationClockwise != 270)
    throw std::invalid_argument("rotation must be 0/90/180/270");
  size_t channels;
  switch (f.format) {
    case PixelFormat::RGB888:
      channels = 3;
      break;
    case PixelFormat::RGBA8888:
    case PixelFormat::BGRA8888:
      channels = 4;
      break;
    default:
      throw std::invalid_argument("unsupported pixel format");
  }
  const size_t row = static_cast<size_t>(f.width) * channels;
  if (f.rowStrideBytes < row || f.rowStrideBytes > SIZE_MAX / static_cast<size_t>(f.height) ||
      f.sizeBytes < static_cast<size_t>(f.height - 1) * f.rowStrideBytes + row)
    throw std::invalid_argument("buffer too small or invalid stride");
}
std::array<int, 2> uprightSize(const FrameView& f) {
  return f.rotationClockwise == 90 || f.rotationClockwise == 270
             ? std::array<int, 2>{f.height, f.width}
             : std::array<int, 2>{f.width, f.height};
}
std::array<float, 3> sampleRgb(const FrameView& f, float x, float y) {
  auto size = uprightSize(f);
  if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 || x > size[0] - 1 ||
      y > size[1] - 1)
    return {0, 0, 0};
  if (f.bufferMirrored) x = size[0] - 1 - x;
  float bx = x, by = y;
  switch (f.rotationClockwise) {
    case 90:
      bx = y;
      by = f.height - 1 - x;
      break;
    case 180:
      bx = f.width - 1 - x;
      by = f.height - 1 - y;
      break;
    case 270:
      bx = f.width - 1 - y;
      by = x;
      break;
  }
  int x0 = static_cast<int>(bx), y0 = static_cast<int>(by), x1 = std::min(x0 + 1, f.width - 1),
      y1 = std::min(y0 + 1, f.height - 1);
  float ax = bx - x0, ay = by - y0;
  std::array<float, 3> out{};
  const size_t channels = f.format == PixelFormat::RGB888 ? 3 : 4;
  for (size_t c = 0; c < 3; ++c) {
    const size_t channel = f.format == PixelFormat::BGRA8888 ? 2 - c : c;
    auto read = [&](int xx, int yy) {
      return f.data[static_cast<size_t>(yy) * f.rowStrideBytes +
                    static_cast<size_t>(xx) * channels + channel] /
             255.f;
    };
    out[c] = (1 - ay) * ((1 - ax) * read(x0, y0) + ax * read(x1, y0)) +
             ay * ((1 - ax) * read(x0, y1) + ax * read(x1, y1));
  }
  return out;
}
std::vector<float> sampleTensor(const FrameView& f, const Roi& roi, int size, float minimum) {
  if (size <= 0 || size > 1024 || !std::isfinite(roi.side) || roi.side <= 0 ||
      !std::isfinite(roi.cx) || !std::isfinite(roi.cy) || !std::isfinite(roi.angle))
    throw std::invalid_argument("invalid crop");
  std::vector<float> out(static_cast<size_t>(size) * size * 3);
  float cs = std::cos(roi.angle), sn = std::sin(roi.angle);
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      float dx = ((x + .5f) / size - .5f) * roi.side, dy = ((y + .5f) / size - .5f) * roi.side;
      auto rgb = sampleRgb(f, roi.cx + cs * dx - sn * dy - .5f, roi.cy + sn * dx + cs * dy - .5f);
      for (size_t c = 0; c < 3; ++c)
        out[(static_cast<size_t>(y) * size + x) * 3 + c] = minimum + (1 - minimum) * rgb[c];
    }
  return out;
}
Point3 projectPoint(const Roi& r, float x, float y, float z, int size) {
  float dx = (x / size - .5f) * r.side, dy = (y / size - .5f) * r.side;
  return {r.cx + std::cos(r.angle) * dx - std::sin(r.angle) * dy,
          r.cy + std::sin(r.angle) * dx + std::cos(r.angle) * dy, z / size * r.side};
}
}  // namespace motionaccess
