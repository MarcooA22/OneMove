#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>

#include "motion_access.h"
namespace {
std::string token(std::istream& in) {
  std::string t;
  while (in >> t) {
    if (t[0] == '#') {
      std::getline(in, t);
      continue;
    }
    return t;
  }
  throw std::runtime_error("truncated PPM header");
}
}  // namespace
int main(int argc, char** argv) {
  try {
    if (argc != 5 && argc != 7) {
      std::cerr << "usage: motionaccess_infer detector.ms landmark.ms image.ppm repetitions "
                   "[rotationClockwise mirrored0or1]\n";
      return 2;
    }
    std::ifstream in(argv[3], std::ios::binary);
    if (token(in) != "P6") throw std::runtime_error("need P6 RGB PPM");
    int w = std::stoi(token(in)), h = std::stoi(token(in)), max = std::stoi(token(in));
    if (w < 2 || h < 2 || w > 8192 || h > 8192 || max != 255)
      throw std::runtime_error("invalid PPM shape/range");
    if (!std::isspace(in.get())) throw std::runtime_error("invalid PPM separator");
    std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 3);
    in.read(reinterpret_cast<char*>(pixels.data()), pixels.size());
    if (static_cast<size_t>(in.gcount()) != pixels.size())
      throw std::runtime_error("truncated PPM pixels");
    int n = std::stoi(argv[4]);
    if (n < 1 || n > 1000) throw std::runtime_error("repetitions must be 1..1000");
    int rotation = argc == 7 ? std::stoi(argv[5]) : 0;
    int mirrored = argc == 7 ? std::stoi(argv[6]) : 0;
    if (mirrored != 0 && mirrored != 1) throw std::runtime_error("mirrored must be 0 or 1");
    motionaccess::MotionAccess engine;
    engine.initialize(argv[1], argv[2]);
    motionaccess::FrameResult r;
    std::vector<double> latencies;
    for (int i = 0; i < n; ++i) {
      motionaccess::FrameView frame{pixels.data(),
                                    pixels.size(),
                                    w,
                                    h,
                                    static_cast<size_t>(w) * 3,
                                    motionaccess::PixelFormat::RGB888,
                                    rotation,
                                    mirrored != 0,
                                    i * 33};
      r = engine.processFrame(frame);
      latencies.push_back(r.vision.totalMs);
    }
    const auto& f = r.features;
    std::cout << std::fixed << std::setprecision(6)
              << "{\"runtime\":\"native-mindspore\",\"fixtureRepeated\":true,\"iterations\":" << n
              << ",\"width\":" << w << ",\"height\":" << h
              << ",\"present\":" << (r.vision.landmarks.present ? "true" : "false")
              << ",\"quality\":" << r.vision.landmarks.quality << ",\"meanPipelineMs\":"
              << std::accumulate(latencies.begin(), latencies.end(), 0.0) / n
              << ",\"features\":{\"valid\":" << (f.valid ? "true" : "false")
              << ",\"yawProxy\":" << f.yawProxy << ",\"mouthAspect\":" << f.mouthAspect
              << ",\"leftEar\":" << f.leftEar << ",\"rightEar\":" << f.rightEar
              << "},\"landmarks\":[";
    if (r.vision.landmarks.present)
      for (size_t i = 0; i < 468; ++i) {
        const auto& p = r.vision.landmarks.points[i];
        if (i) std::cout << ',';
        std::cout << '[' << p.x << ',' << p.y << ',' << p.z << ']';
      }
    std::cout << "]}\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
