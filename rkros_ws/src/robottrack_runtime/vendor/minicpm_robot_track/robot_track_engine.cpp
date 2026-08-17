// Copyright (c) 2026 by Rockchip Electronics Co., Ltd. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "robot_track_engine.h"

#include "robot_track_tokenizer.h"
#include "robottrack_runtime/feature_history.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "float16.h"
#include "rknn3_api.h"

namespace minicpm_robot_track
{
namespace
{

constexpr std::size_t kImageChannels = 3;
constexpr std::size_t kImageHeight = 384;
constexpr std::size_t kImageWidth = 384;
constexpr std::size_t kImageElements = kImageChannels * kImageHeight * kImageWidth;
constexpr std::size_t kDinoDim = 384;
constexpr std::size_t kSiglipDim = 1152;
constexpr std::size_t kVisualDim = kDinoDim + kSiglipDim;
constexpr std::size_t kHiddenSize = 1024;
constexpr std::size_t kTextSlots = 128;
constexpr std::size_t kHistoryFrames = 31;
constexpr std::size_t kCoarseTokensPerFrame = 4;
constexpr std::size_t kCoarseElementsPerFrame = kCoarseTokensPerFrame * kVisualDim;
constexpr std::size_t kFineTokens = 64;
constexpr std::size_t kSequenceLength = 349;
constexpr std::size_t kTrajectoryElements = 24;
static_assert(
  kSequenceLength ==
  kTextSlots + kHistoryFrames * (1 + kCoarseTokensPerFrame) + 1 + kFineTokens + 1,
  "policy sequence constants are inconsistent");
static_assert(sizeof(float16) == 2, "RKNN float16 must occupy two bytes");

std::string JoinPath(const std::string & directory, const std::string & name)
{
  if (directory.empty() || directory.back() == '/') {
    return directory + name;
  }
  return directory + "/" + name;
}

bool FileExists(const std::string & path)
{
  std::ifstream stream(path, std::ios::binary);
  return stream.good();
}

template<typename T>
std::vector<T> LoadBinary(const std::string & path)
{
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  if (!stream) {
    throw std::runtime_error("failed to open binary asset: " + path);
  }
  const std::streamsize bytes = stream.tellg();
  if (bytes < 0 || bytes % static_cast<std::streamsize>(sizeof(T)) != 0) {
    throw std::runtime_error("invalid binary asset size: " + path);
  }
  stream.seekg(0, std::ios::beg);
  std::vector<T> values(static_cast<std::size_t>(bytes) / sizeof(T));
  if (!stream.read(reinterpret_cast<char *>(values.data()), bytes)) {
    throw std::runtime_error("failed to read binary asset: " + path);
  }
  return values;
}

void RequireSize(std::size_t actual, std::size_t expected, const std::string & name)
{
  if (actual != expected) {
    throw std::runtime_error(
            name + " has " + std::to_string(actual) + " elements, expected " +
            std::to_string(expected));
  }
}

std::size_t DtypeSize(rknn3_tensor_type dtype)
{
  switch (dtype) {
    case RKNN3_TENSOR_FLOAT32:
    case RKNN3_TENSOR_INT32:
    case RKNN3_TENSOR_UINT32:
      return 4;
    case RKNN3_TENSOR_FLOAT16:
    case RKNN3_TENSOR_INT16:
    case RKNN3_TENSOR_UINT16:
    case RKNN3_TENSOR_BFLOAT16:
      return 2;
    case RKNN3_TENSOR_INT8:
    case RKNN3_TENSOR_UINT8:
    case RKNN3_TENSOR_BOOL:
      return 1;
    case RKNN3_TENSOR_INT64:
    case RKNN3_TENSOR_UINT64:
      return 8;
    default:
      throw std::runtime_error("unsupported RKNN tensor dtype");
  }
}

std::size_t TensorOffset(const rknn3_tensor_attr & attr, std::size_t index)
{
  if (attr.n_stride != attr.n_dims || attr.n_dims == 0) {
    return index;
  }
  std::size_t offset = 0;
  for (std::size_t reverse = 0; reverse < attr.n_dims; ++reverse) {
    const std::size_t dimension = attr.n_dims - reverse - 1;
    const std::size_t coordinate = index % attr.shape[dimension];
    index /= attr.shape[dimension];
    offset += coordinate * attr.stride[dimension];
  }
  return offset;
}

bool TensorIsContiguous(const rknn3_tensor_attr & attr)
{
  if (attr.n_stride != attr.n_dims || attr.n_dims == 0) {
    return false;
  }
  std::size_t expected_stride = 1;
  for (std::size_t reverse = 0; reverse < attr.n_dims; ++reverse) {
    const std::size_t dimension = attr.n_dims - reverse - 1;
    if (attr.stride[dimension] != expected_stride) {
      return false;
    }
    expected_stride *= attr.shape[dimension];
  }
  return true;
}

enum class HostType {kFloat16, kInt32, kUInt8};

struct InputView
{
  const void * data;
  std::size_t elements;
  HostType type;
};

void WriteInput(const InputView & source, const rknn3_tensor_attr & attr, void * destination)
{
  if (source.data == nullptr || source.elements != attr.n_elems) {
    throw std::runtime_error(std::string("input element mismatch: ") + attr.name);
  }
  std::memset(destination, 0, attr.aligned_size);
  const std::size_t item_size = DtypeSize(attr.dtype);
  if (TensorIsContiguous(attr)) {
    if (source.type == HostType::kFloat16 && attr.dtype == RKNN3_TENSOR_FLOAT16) {
      std::memcpy(destination, source.data, source.elements * sizeof(float16));
      return;
    }
    if (source.type == HostType::kInt32 && attr.dtype == RKNN3_TENSOR_INT32) {
      std::memcpy(destination, source.data, source.elements * sizeof(std::int32_t));
      return;
    }
    if (source.type == HostType::kUInt8 && attr.dtype == RKNN3_TENSOR_UINT8) {
      std::memcpy(destination, source.data, source.elements * sizeof(std::uint8_t));
      return;
    }
  }

  for (std::size_t index = 0; index < source.elements; ++index) {
    const std::size_t offset = TensorOffset(attr, index) * item_size;
    if (offset + item_size > attr.aligned_size) {
      throw std::runtime_error(std::string("input stride exceeds buffer: ") + attr.name);
    }
    auto * target = static_cast<std::uint8_t *>(destination) + offset;
    if (source.type == HostType::kFloat16 && attr.dtype == RKNN3_TENSOR_FLOAT16) {
      std::memcpy(target, static_cast<const float16 *>(source.data) + index, sizeof(float16));
    } else if (source.type == HostType::kInt32 && attr.dtype == RKNN3_TENSOR_INT32) {
      std::memcpy(
        target, static_cast<const std::int32_t *>(source.data) + index,
        sizeof(std::int32_t));
    } else if (source.type == HostType::kUInt8 && attr.dtype == RKNN3_TENSOR_UINT8) {
      *target = static_cast<const std::uint8_t *>(source.data)[index];
    } else {
      throw std::runtime_error(std::string("unsupported input dtype for ") + attr.name);
    }
  }
}

std::vector<float16> ReadFloat16Output(
  const rknn3_tensor_attr & attr, const void * source)
{
  if (attr.dtype != RKNN3_TENSOR_FLOAT16) {
    throw std::runtime_error(std::string("FP16 output required for ") + attr.name);
  }
  std::vector<float16> result(attr.n_elems);
  if (TensorIsContiguous(attr)) {
    std::memcpy(result.data(), source, result.size() * sizeof(float16));
    return result;
  }
  for (std::size_t index = 0; index < result.size(); ++index) {
    const std::size_t offset = TensorOffset(attr, index) * sizeof(float16);
    if (offset + sizeof(float16) > attr.aligned_size) {
      throw std::runtime_error(std::string("output stride exceeds buffer: ") + attr.name);
    }
    std::memcpy(
      &result[index], static_cast<const std::uint8_t *>(source) + offset,
      sizeof(float16));
  }
  return result;
}

const std::string & SelectedDeviceId()
{
  static const std::string device_id = []() {
#if defined(ROBOT_TRACK_RKNN_NATIVE)
      return std::string();
#else
      const char * configured = std::getenv("RKNN3_DEVICE_ID");
      if (configured != nullptr && configured[0] != '\0') {
        return std::string(configured);
      }
      rknn3_devices devices{};
      if (rknn3_find_devices(&devices) != RKNN3_SUCCESS || devices.n_devices <= 1) {
        return std::string();
      }
      for (std::uint32_t index = 0; index < devices.n_devices; ++index) {
        if (std::strcmp(devices.devices[index].type, "PCIE") == 0) {
          return std::string(devices.devices[index].id);
        }
      }
      return std::string(devices.devices[0].id);
#endif
    }();
  return device_id;
}

class RknnModel
{
public:
  RknnModel() = default;
  RknnModel(const RknnModel &) = delete;
  RknnModel & operator=(const RknnModel &) = delete;
  ~RknnModel() {Release();}

  void Init(
    const std::string & label, const std::string & model_path,
    const std::string & weight_path, std::uint32_t core_mask)
  {
    label_ = label;
    const std::string & device_id = SelectedDeviceId();
    rknn3_init_extend init_extend{};
    init_extend.device_id = device_id.empty() ? nullptr : const_cast<char *>(device_id.c_str());
    Check(rknn3_init(&context_, init_extend.device_id == nullptr ? nullptr : &init_extend),
      "rknn3_init");
    Check(rknn3_load_model_from_path(context_, model_path.c_str(), weight_path.c_str()),
      "rknn3_load_model_from_path");
    rknn3_config config{};
    config.run_core_mask = core_mask;
    Check(rknn3_model_init(context_, &config), "rknn3_model_init");
    Check(rknn3_query(context_, RKNN3_QUERY_IN_OUT_NUM, &io_num_, sizeof(io_num_)),
      "RKNN3_QUERY_IN_OUT_NUM");

    input_attrs_.resize(io_num_.n_input);
    output_attrs_.resize(io_num_.n_output);
    inputs_.resize(io_num_.n_input);
    outputs_.resize(io_num_.n_output);
    for (std::uint32_t index = 0; index < io_num_.n_input; ++index) {
      input_attrs_[index] = {};
      input_attrs_[index].index = index;
      Check(rknn3_query(
          context_, RKNN3_QUERY_INPUT_ATTR, &input_attrs_[index],
          sizeof(rknn3_tensor_attr)), "RKNN3_QUERY_INPUT_ATTR");
      inputs_[index].attr = &input_attrs_[index];
      inputs_[index].mem = rknn3_create_mem(
        context_, input_attrs_[index].aligned_size, input_attrs_[index].core_id,
        RKNN3_FLAG_MEMORY_CACHEABLE);
      if (inputs_[index].mem == nullptr) {
        throw std::runtime_error(label_ + " input allocation failed");
      }
    }
    for (std::uint32_t index = 0; index < io_num_.n_output; ++index) {
      output_attrs_[index] = {};
      output_attrs_[index].index = index;
      Check(rknn3_query(
          context_, RKNN3_QUERY_OUTPUT_ATTR, &output_attrs_[index],
          sizeof(rknn3_tensor_attr)), "RKNN3_QUERY_OUTPUT_ATTR");
      outputs_[index].attr = &output_attrs_[index];
      outputs_[index].mem = rknn3_create_mem(
        context_, output_attrs_[index].aligned_size, output_attrs_[index].core_id,
        RKNN3_FLAG_MEMORY_CACHEABLE);
      if (outputs_[index].mem == nullptr) {
        throw std::runtime_error(label_ + " output allocation failed");
      }
    }
  }

  void RequireIoDtypes(
    std::initializer_list<rknn3_tensor_type> inputs,
    std::initializer_list<rknn3_tensor_type> outputs) const
  {
    if (inputs.size() != input_attrs_.size() || outputs.size() != output_attrs_.size()) {
      throw std::runtime_error(label_ + " input/output count violates the release contract");
    }
    std::size_t index = 0;
    for (const auto expected : inputs) {
      if (input_attrs_[index++].dtype != expected) {
        throw std::runtime_error(label_ + " input dtype violates the release contract");
      }
    }
    index = 0;
    for (const auto expected : outputs) {
      if (output_attrs_[index++].dtype != expected) {
        throw std::runtime_error(label_ + " output dtype violates the release contract");
      }
    }
  }

  std::vector<std::vector<float16>> Run(const std::vector<InputView> & values)
  {
    if (values.size() != inputs_.size()) {
      throw std::runtime_error(label_ + " input count mismatch");
    }
    for (std::size_t index = 0; index < values.size(); ++index) {
      WriteInput(values[index], input_attrs_[index], inputs_[index].mem->virt_addr);
      Check(rknn3_mem_sync(context_, inputs_[index].mem, RKNN3_MEMORY_SYNC_TO_DEVICE),
        "input memory sync");
    }
    Check(rknn3_run(
        context_, inputs_.data(), io_num_.n_input, outputs_.data(), io_num_.n_output),
      "rknn3_run");
    std::vector<std::vector<float16>> result;
    result.reserve(outputs_.size());
    for (std::size_t index = 0; index < outputs_.size(); ++index) {
      Check(rknn3_mem_sync(context_, outputs_[index].mem, RKNN3_MEMORY_SYNC_FROM_DEVICE),
        "output memory sync");
      result.push_back(ReadFloat16Output(
          output_attrs_[index], outputs_[index].mem->virt_addr));
    }
    return result;
  }

private:
  void Check(int result, const char * operation) const
  {
    if (result != RKNN3_SUCCESS) {
      throw std::runtime_error(
              label_ + " " + operation + " failed: ret=" + std::to_string(result));
    }
  }

  void Release()
  {
    for (auto & tensor : inputs_) {
      if (tensor.mem != nullptr && context_ != 0) {
        rknn3_destroy_mem(context_, tensor.mem);
      }
      tensor.mem = nullptr;
    }
    for (auto & tensor : outputs_) {
      if (tensor.mem != nullptr && context_ != 0) {
        rknn3_destroy_mem(context_, tensor.mem);
      }
      tensor.mem = nullptr;
    }
    if (context_ != 0) {
      rknn3_destroy(context_);
    }
    context_ = 0;
  }

  std::string label_;
  rknn3_context context_{0};
  rknn3_input_output_num io_num_{};
  std::vector<rknn3_tensor_attr> input_attrs_;
  std::vector<rknn3_tensor_attr> output_attrs_;
  std::vector<rknn3_tensor> inputs_;
  std::vector<rknn3_tensor> outputs_;
};

std::pair<std::string, std::string> ModelPaths(
  const std::string & model_dir, const std::string & stem)
{
  const std::string model_path = JoinPath(model_dir, stem + ".rknn");
  const std::string weight_path = JoinPath(model_dir, stem + ".weight");
  if (!FileExists(model_path) || !FileExists(weight_path)) {
    throw std::runtime_error("missing RKNN model pair: " + stem);
  }
  return {model_path, weight_path};
}

void InitModel(
  RknnModel * model, const std::string & label, const std::string & model_dir,
  const std::string & stem, std::uint32_t core_mask)
{
  const auto paths = ModelPaths(model_dir, stem);
  model->Init(label, paths.first, paths.second, core_mask);
}

std::vector<float16> ConcatenateVisual(
  const std::vector<float16> & dino, const std::vector<float16> & siglip,
  std::size_t tokens)
{
  RequireSize(dino.size(), tokens * kDinoDim, "DINO features");
  RequireSize(siglip.size(), tokens * kSiglipDim, "SigLIP features");
  std::vector<float16> result(tokens * kVisualDim);
  for (std::size_t token = 0; token < tokens; ++token) {
    auto * target = result.data() + token * kVisualDim;
    std::copy_n(dino.data() + token * kDinoDim, kDinoDim, target);
    std::copy_n(siglip.data() + token * kSiglipDim, kSiglipDim, target + kDinoDim);
  }
  return result;
}

std::vector<float16> ToFloat16(const std::vector<float> & source)
{
  std::vector<float16> result(source.size());
  for (std::size_t index = 0; index < source.size(); ++index) {
    result[index] = fp32_to_fp16(source[index]);
  }
  return result;
}

struct PolicyAssets
{
  std::vector<float16> embedding;
  std::vector<float16> history_markers;
  std::vector<float16> current_marker;
  std::vector<float16> control_query;
  std::size_t vocabulary_size{0};
};

PolicyAssets LoadPolicyAssets(const std::string & policy_dir)
{
  PolicyAssets assets;
  assets.embedding = LoadBinary<float16>(JoinPath(policy_dir, "token_embedding.f16.bin"));
  if (assets.embedding.size() % kHiddenSize != 0) {
    throw std::runtime_error("token embedding size is not divisible by hidden size");
  }
  assets.vocabulary_size = assets.embedding.size() / kHiddenSize;
  const auto history = LoadBinary<float>(JoinPath(policy_dir, "history_markers.f32.bin"));
  const auto current = LoadBinary<float>(JoinPath(policy_dir, "current_marker.f32.bin"));
  const auto control = LoadBinary<float>(JoinPath(policy_dir, "control_query.f32.bin"));
  RequireSize(history.size(), kHistoryFrames * kHiddenSize, "history markers");
  RequireSize(current.size(), kHiddenSize, "current marker");
  RequireSize(control.size(), kHiddenSize, "control query");
  assets.history_markers = ToFloat16(history);
  assets.current_marker = ToFloat16(current);
  assets.control_query = ToFloat16(control);
  return assets;
}

std::vector<float16> BuildPolicySequence(
  const PolicyAssets & assets, const std::vector<std::int64_t> & input_ids,
  const std::vector<float16> & coarse, const std::vector<float16> & fine,
  std::vector<float16> * full_mask, std::vector<std::int32_t> * position_ids)
{
  if (input_ids.empty() || input_ids.size() > kTextSlots) {
    throw std::runtime_error("input_ids must contain 1..128 tokens");
  }
  RequireSize(coarse.size(), kHistoryFrames * kCoarseTokensPerFrame * kHiddenSize,
    "adapter coarse output");
  RequireSize(fine.size(), kFineTokens * kHiddenSize, "adapter fine output");

  const float16 zero = fp32_to_fp16(0.0F);
  const float16 one = fp32_to_fp16(1.0F);
  std::vector<float16> sequence(kSequenceLength * kHiddenSize, zero);
  full_mask->assign(kSequenceLength, one);
  position_ids->assign(kSequenceLength, 0);

  for (std::size_t token = 0; token < kTextSlots; ++token) {
    const std::int64_t token_id = token < input_ids.size() ? input_ids[token] : 0;
    if (token_id < 0 || static_cast<std::size_t>(token_id) >= assets.vocabulary_size) {
      throw std::runtime_error("token id is outside the embedding table");
    }
    (*full_mask)[token] = token < input_ids.size() ? one : zero;
    const auto * source = assets.embedding.data() +
      static_cast<std::size_t>(token_id) * kHiddenSize;
    std::memcpy(
      sequence.data() + token * kHiddenSize, source, kHiddenSize * sizeof(float16));
  }

  const std::size_t history_start = kTextSlots;
  for (std::size_t frame = 0; frame < kHistoryFrames; ++frame) {
    const std::size_t destination = history_start + frame * 5;
    std::copy_n(
      assets.history_markers.data() + frame * kHiddenSize, kHiddenSize,
      sequence.data() + destination * kHiddenSize);
    std::copy_n(
      coarse.data() + frame * kCoarseTokensPerFrame * kHiddenSize,
      kCoarseTokensPerFrame * kHiddenSize,
      sequence.data() + (destination + 1) * kHiddenSize);
  }
  const std::size_t current_start = history_start + kHistoryFrames * 5;
  std::copy(assets.current_marker.begin(), assets.current_marker.end(),
    sequence.data() + current_start * kHiddenSize);
  std::copy(fine.begin(), fine.end(), sequence.data() + (current_start + 1) * kHiddenSize);
  std::copy(assets.control_query.begin(), assets.control_query.end(),
    sequence.data() + (kSequenceLength - 1) * kHiddenSize);

  std::int32_t cumulative = 0;
  for (std::size_t token = 0; token < kSequenceLength; ++token) {
    const bool active = token >= kTextSlots || token < input_ids.size();
    if (active) {
      (*position_ids)[token] = cumulative++;
    } else {
      (*position_ids)[token] = static_cast<std::int32_t>(kSequenceLength - 1);
    }
  }
  return sequence;
}

void SetError(std::string * error, const std::string & message)
{
  if (error != nullptr) {
    *error = message;
  }
}

}  // namespace

class RobotTrackEngine::Impl
{
public:
  explicit Impl(const EngineConfig & config)
  : tokenizer_(JoinPath(config.policy_dir, "tokenizer.json")),
    assets_(LoadPolicyAssets(config.policy_dir)),
    history_(kHistoryFrames, kCoarseElementsPerFrame)
  {
    InitModel(&dino_, "DINO W8A16", config.model_dir, "dinov3_w8a16",
      config.dino_core_mask);
    InitModel(&siglip_, "SigLIP W8A16", config.model_dir, "siglip_w8a16",
      config.siglip_core_mask);
    InitModel(&adapter_, "Policy Adapter FP16", config.model_dir, "policy_adapter_fp",
      config.policy_core_mask);
    InitModel(&backbone_, "Policy Backbone W8A16", config.model_dir,
      "policy_backbone_w8a16", config.policy_core_mask);
    InitModel(&head_, "Policy Head FP16", config.model_dir, "policy_head_fp",
      config.policy_core_mask);

    dino_.RequireIoDtypes(
      {RKNN3_TENSOR_UINT8}, {RKNN3_TENSOR_FLOAT16, RKNN3_TENSOR_FLOAT16});
    siglip_.RequireIoDtypes(
      {RKNN3_TENSOR_UINT8}, {RKNN3_TENSOR_FLOAT16, RKNN3_TENSOR_FLOAT16});
    adapter_.RequireIoDtypes(
      {RKNN3_TENSOR_FLOAT16, RKNN3_TENSOR_FLOAT16},
      {RKNN3_TENSOR_FLOAT16, RKNN3_TENSOR_FLOAT16});
    backbone_.RequireIoDtypes(
      {RKNN3_TENSOR_FLOAT16, RKNN3_TENSOR_FLOAT16, RKNN3_TENSOR_INT32},
      {RKNN3_TENSOR_FLOAT16});
    head_.RequireIoDtypes({RKNN3_TENSOR_FLOAT16}, {RKNN3_TENSOR_FLOAT16});
    stats_.initialization_count = 1;
  }

  bool SetInstruction(
    std::uint64_t version, const std::string & text, std::string * error)
  {
    if (version == 0 || text.empty()) {
      SetError(error, "instruction version must be non-zero and text must not be empty");
      return false;
    }
    if (has_instruction_ && version < instruction_version_) {
      SetError(error, "instruction version rollback");
      return false;
    }
    if (has_instruction_ && version == instruction_version_) {
      if (text != instruction_text_) {
        SetError(error, "instruction text changed without a version increment");
        return false;
      }
      ++stats_.instruction_cache_hits;
      if (error != nullptr) {
        error->clear();
      }
      return true;
    }

    try {
      auto tokens = tokenizer_.Encode(text, kTextSlots);
      if (tokens.empty()) {
        throw std::runtime_error("tokenizer returned an empty instruction");
      }
      instruction_tokens_ = std::move(tokens);
      instruction_version_ = version;
      instruction_text_ = text;
      has_instruction_ = true;
      ++stats_.instruction_tokenizations;
      if (error != nullptr) {
        error->clear();
      }
      return true;
    } catch (const std::exception & exception) {
      SetError(error, exception.what());
      return false;
    }
  }

  bool Infer(
    const RgbFrameView & frame, std::array<float, 24> * trajectory,
    std::string * error)
  {
    if (trajectory == nullptr || frame.data == nullptr || frame.size != kImageElements ||
      frame.width != kImageWidth || frame.height != kImageHeight ||
      frame.stride != kImageWidth * kImageChannels)
    {
      ++stats_.inference_failures;
      SetError(error, "frame violates exact 384x384 contiguous RGB888 contract");
      return false;
    }
    if (!has_instruction_) {
      ++stats_.inference_failures;
      SetError(error, "instruction is not ready");
      return false;
    }

    try {
      auto dino_outputs = dino_.Run({{frame.data, frame.size, HostType::kUInt8}});
      auto siglip_outputs = siglip_.Run({{frame.data, frame.size, HostType::kUInt8}});
      if (dino_outputs.size() != 2 || siglip_outputs.size() != 2) {
        throw std::runtime_error("vision model requires coarse and fine outputs");
      }
      std::vector<float16> current_coarse = ConcatenateVisual(
        dino_outputs[0], siglip_outputs[0], kCoarseTokensPerFrame);
      std::vector<float16> current_fine = ConcatenateVisual(
        dino_outputs[1], siglip_outputs[1], kFineTokens);
      std::vector<float16> packed_coarse = history_.Pack(current_coarse);

      auto adapter_outputs = adapter_.Run({
          {packed_coarse.data(), packed_coarse.size(), HostType::kFloat16},
          {current_fine.data(), current_fine.size(), HostType::kFloat16},
        });
      if (adapter_outputs.size() != 2) {
        throw std::runtime_error("Policy Adapter requires two outputs");
      }
      std::vector<float16> full_mask;
      std::vector<std::int32_t> position_ids;
      std::vector<float16> sequence = BuildPolicySequence(
        assets_, instruction_tokens_, adapter_outputs[0], adapter_outputs[1],
        &full_mask, &position_ids);
      auto backbone_outputs = backbone_.Run({
          {sequence.data(), sequence.size(), HostType::kFloat16},
          {full_mask.data(), full_mask.size(), HostType::kFloat16},
          {position_ids.data(), position_ids.size(), HostType::kInt32},
        });
      if (backbone_outputs.size() != 1) {
        throw std::runtime_error("Policy Backbone requires one output");
      }
      RequireSize(backbone_outputs[0].size(), kHiddenSize, "Policy Backbone output");
      auto head_outputs = head_.Run({
          {backbone_outputs[0].data(), backbone_outputs[0].size(), HostType::kFloat16},
        });
      if (head_outputs.size() != 1) {
        throw std::runtime_error("Policy Head requires one output");
      }
      RequireSize(head_outputs[0].size(), kTrajectoryElements, "trajectory output");

      std::array<float, kTrajectoryElements> candidate{};
      for (std::size_t index = 0; index < candidate.size(); ++index) {
        candidate[index] = fp16_to_fp32(head_outputs[0][index]);
        if (!std::isfinite(candidate[index])) {
          throw std::runtime_error("trajectory contains NaN or Inf");
        }
      }
      history_.Commit(current_coarse);
      *trajectory = candidate;
      ++stats_.inference_count;
      if (error != nullptr) {
        error->clear();
      }
      return true;
    } catch (const std::exception & exception) {
      ++stats_.inference_failures;
      SetError(error, exception.what());
      return false;
    }
  }

  void ResetHistory() {history_.Reset();}

  EngineStats Stats() const
  {
    EngineStats result = stats_;
    result.history_size = history_.Size();
    return result;
  }

private:
  RknnModel dino_;
  RknnModel siglip_;
  RknnModel adapter_;
  RknnModel backbone_;
  RknnModel head_;
  RobotTrackTokenizer tokenizer_;
  PolicyAssets assets_;
  robottrack_runtime::FeatureHistory<float16> history_;
  std::vector<std::int64_t> instruction_tokens_;
  std::string instruction_text_;
  std::uint64_t instruction_version_{0};
  EngineStats stats_{};
  bool has_instruction_{false};
};

RobotTrackEngine::RobotTrackEngine(const EngineConfig & config)
: impl_(std::make_unique<Impl>(config)) {}

RobotTrackEngine::~RobotTrackEngine() = default;

bool RobotTrackEngine::SetInstruction(
  std::uint64_t version, const std::string & text, std::string * error)
{
  return impl_->SetInstruction(version, text, error);
}

bool RobotTrackEngine::Infer(
  const RgbFrameView & frame, std::array<float, 24> * trajectory, std::string * error)
{
  return impl_->Infer(frame, trajectory, error);
}

void RobotTrackEngine::ResetHistory() {impl_->ResetHistory();}

EngineStats RobotTrackEngine::Stats() const {return impl_->Stats();}

}  // namespace minicpm_robot_track
