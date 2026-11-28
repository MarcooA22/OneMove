#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace motionaccess {
struct Tensor {
  std::string name;
  std::vector<int64_t> shape;
  std::vector<float> values;
};
class NativeModel {
 public:
  NativeModel();
  ~NativeModel();
  NativeModel(const NativeModel&) = delete;
  NativeModel& operator=(const NativeModel&) = delete;
  void load(const std::string& path, int inputSize, int threads = 2);
  std::vector<Tensor> predict(const std::vector<float>& input);
  void release();

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace motionaccess
