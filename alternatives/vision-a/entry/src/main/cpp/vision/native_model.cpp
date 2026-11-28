#include "vision/native_model.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#if defined(MOTIONACCESS_OHOS)
#include <mindspore/context.h>
#include <mindspore/model.h>
#include <mindspore/tensor.h>
#define AI(name) OH_AI_##name
using ModelHandle = OH_AI_ModelHandle;
using ContextHandle = OH_AI_ContextHandle;
constexpr auto kModelType = OH_AI_MODELTYPE_MINDIR;
constexpr auto kCpu = OH_AI_DEVICETYPE_CPU;
constexpr auto kFloat32 = OH_AI_DATATYPE_NUMBERTYPE_FLOAT32;
#elif defined(MOTIONACCESS_MSLITE)
#include "include/api/context.h"
#include "include/api/model.h"
#endif

namespace motionaccess {
struct NativeModel::Impl {
#if defined(MOTIONACCESS_OHOS)
  ModelHandle model = nullptr;
  ContextHandle context = nullptr;
#elif defined(MOTIONACCESS_MSLITE)
  std::unique_ptr<mindspore::Model> model;
  std::shared_ptr<mindspore::Context> context;
#endif
  size_t elements = 0;
};
NativeModel::NativeModel() : impl_(std::make_unique<Impl>()) {}
NativeModel::~NativeModel() { release(); }
void NativeModel::release() {
#if defined(MOTIONACCESS_OHOS)
  if (impl_->model) AI(ModelDestroy)(&impl_->model);
  if (impl_->context) AI(ContextDestroy)(&impl_->context);
#elif defined(MOTIONACCESS_MSLITE)
  impl_->model.reset();
  impl_->context.reset();
#endif
  impl_->elements = 0;
}
void NativeModel::load(const std::string& path, int size, int threads) {
  release();
#if defined(MOTIONACCESS_OHOS)
  if (threads < 1 || threads > 8) throw std::invalid_argument("threads must be 1..8");
  impl_->context = AI(ContextCreate)();
  if (!impl_->context) throw std::runtime_error("MindSpore context allocation failed");
  AI(ContextSetThreadNum)(impl_->context, threads);
  AI(ContextSetThreadAffinityMode)(impl_->context, 0);
  auto device = AI(DeviceInfoCreate)(kCpu);
  if (!device) {
    release();
    throw std::runtime_error("CPU device allocation failed");
  }
  AI(DeviceInfoSetEnableFP16)(device, false);
  AI(ContextAddDeviceInfo)(impl_->context, device);
  impl_->model = AI(ModelCreate)();
  if (!impl_->model) {
    release();
    throw std::runtime_error("model allocation failed");
  }
  auto status = AI(ModelBuildFromFile)(impl_->model, path.c_str(), kModelType, impl_->context);
  if (static_cast<int>(status) != 0) {
    release();
    throw std::runtime_error("MindSpore build failed, status=" +
                             std::to_string(static_cast<int>(status)));
  }
  auto inputs = AI(ModelGetInputs)(impl_->model);
  if (inputs.handle_num != 1 || !inputs.handle_list) {
    release();
    throw std::runtime_error("model must have one input");
  }
  size_t dims = 0;
  auto shape = AI(TensorGetShape)(inputs.handle_list[0], &dims);
  const int64_t expected[] = {1, size, size, 3};
  if (!shape || dims != 4 || !std::equal(shape, shape + 4, expected) ||
      AI(TensorGetDataType)(inputs.handle_list[0]) != kFloat32) {
    release();
    throw std::runtime_error("expected float32 NHWC [1,N,N,3]");
  }
  impl_->elements = static_cast<size_t>(size) * size * 3;
#elif defined(MOTIONACCESS_MSLITE)
  if (threads < 1 || threads > 8) throw std::invalid_argument("threads must be 1..8");
  // Linux 2.1 C API takes ownership of context, unlike the documented OH_AI flow.
  // Use the C++ host API with explicit shared ownership to keep lifetimes correct.
  impl_->context = std::make_shared<mindspore::Context>();
  impl_->context->SetThreadNum(threads);
  impl_->context->SetThreadAffinity(0);
  auto cpu = std::make_shared<mindspore::CPUDeviceInfo>();
  cpu->SetEnableFP16(false);
  impl_->context->MutableDeviceInfo().push_back(cpu);
  impl_->model = std::make_unique<mindspore::Model>();
  auto status = impl_->model->Build(path, mindspore::kMindIR, impl_->context);
  if (status != mindspore::kSuccess) {
    auto message = status.ToString();
    release();
    throw std::runtime_error("MindSpore build failed: " + message);
  }
  auto inputs = impl_->model->GetInputs();
  if (inputs.size() != 1 || inputs[0].Shape() != std::vector<int64_t>{1, size, size, 3} ||
      inputs[0].DataType() != mindspore::DataType::kNumberTypeFloat32) {
    release();
    throw std::runtime_error("expected float32 NHWC [1,N,N,3]");
  }
  impl_->elements = static_cast<size_t>(size) * size * 3;
#else
  (void)path;
  (void)size;
  (void)threads;
  throw std::runtime_error(
      "no inference backend: set MSLITE_ROOT on host or build with OpenHarmony NDK");
#endif
}
std::vector<Tensor> NativeModel::predict(const std::vector<float>& data) {
#if defined(MOTIONACCESS_OHOS)
  if (!impl_->model || data.size() != impl_->elements)
    throw std::invalid_argument("model not loaded or input size mismatch");
  auto inputs = AI(ModelGetInputs)(impl_->model);
  if (AI(TensorGetDataSize)(inputs.handle_list[0]) != data.size() * sizeof(float))
    throw std::runtime_error("input bytes mismatch");
  auto dst = AI(TensorGetMutableData)(inputs.handle_list[0]);
  if (!dst) throw std::runtime_error("input allocation failed");
  std::memcpy(dst, data.data(), data.size() * sizeof(float));
  auto outputs = AI(ModelGetOutputs)(impl_->model);
  auto status = AI(ModelPredict)(impl_->model, inputs, &outputs, nullptr, nullptr);
  if (static_cast<int>(status) != 0)
    throw std::runtime_error("MindSpore predict failed, status=" +
                             std::to_string(static_cast<int>(status)));
  std::vector<Tensor> result;
  if (!outputs.handle_list) throw std::runtime_error("null model outputs");
  for (size_t i = 0; i < outputs.handle_num; ++i) {
    auto handle = outputs.handle_list[i];
    auto count = AI(TensorGetElementNum)(handle);
    if (count <= 0 || count > 10000000 || AI(TensorGetDataType)(handle) != kFloat32 ||
        AI(TensorGetDataSize)(handle) != static_cast<size_t>(count) * sizeof(float))
      throw std::runtime_error("unsupported output tensor");
    size_t dims = 0;
    auto shape = AI(TensorGetShape)(handle, &dims);
    auto ptr = static_cast<const float*>(AI(TensorGetData)(handle));
    if (!shape || !ptr) throw std::runtime_error("null tensor data");
    auto name = AI(TensorGetName)(handle);
    result.push_back({name ? name : "", {shape, shape + dims}, {ptr, ptr + count}});
  }
  return result;
#elif defined(MOTIONACCESS_MSLITE)
  if (!impl_->model || data.size() != impl_->elements)
    throw std::invalid_argument("model not loaded or input size mismatch");
  auto inputs = impl_->model->GetInputs();
  if (inputs[0].DataSize() != data.size() * sizeof(float))
    throw std::runtime_error("input bytes mismatch");
  auto dst = inputs[0].MutableData();
  if (!dst) throw std::runtime_error("input allocation failed");
  std::memcpy(dst, data.data(), data.size() * sizeof(float));
  std::vector<mindspore::MSTensor> outputs;
  auto status = impl_->model->Predict(inputs, &outputs);
  if (status != mindspore::kSuccess)
    throw std::runtime_error("MindSpore predict failed: " + status.ToString());
  std::vector<Tensor> result;
  for (const auto& tensor : outputs) {
    auto count = tensor.ElementNum();
    auto ptr = static_cast<const float*>(tensor.Data().get());
    if (count <= 0 || count > 10000000 || !ptr ||
        tensor.DataType() != mindspore::DataType::kNumberTypeFloat32 ||
        tensor.DataSize() != static_cast<size_t>(count) * sizeof(float))
      throw std::runtime_error("unsupported output tensor");
    result.push_back({tensor.Name(), tensor.Shape(), {ptr, ptr + count}});
  }
  return result;
#else
  (void)data;
  throw std::runtime_error("no inference backend configured");
#endif
}
}  // namespace motionaccess
