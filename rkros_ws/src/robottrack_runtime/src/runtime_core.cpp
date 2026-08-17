#include "robottrack_runtime/runtime_core.hpp"

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace robottrack_runtime
{
namespace
{

void ValidateConfig(const RuntimeConfig & config)
{
  if (!std::isfinite(config.max_image_age_sec) || config.max_image_age_sec <= 0.0 ||
    !std::isfinite(config.future_tolerance_sec) || config.future_tolerance_sec < 0.0 ||
    !std::isfinite(config.trajectory_dt_sec) || config.trajectory_dt_sec <= 0.0 ||
    !std::isfinite(config.point0_tolerance) || config.point0_tolerance < 0.0)
  {
    throw std::invalid_argument("invalid RuntimeConfig");
  }
}

}  // namespace

RuntimeCore::RuntimeCore(std::unique_ptr<InferenceEngine> engine, RuntimeConfig config)
: engine_(std::move(engine)), config_(config)
{
  if (!engine_) {
    throw std::invalid_argument("inference engine must not be null");
  }
  ValidateConfig(config_);
}

InstructionUpdateResult RuntimeCore::SetInstruction(
  std::uint64_t version, const std::string & text)
{
  if (version == 0 || text.empty()) {
    ++stats_.rejected_instructions;
    return InstructionUpdateResult::kInvalid;
  }
  if (has_instruction_ && version < instruction_version_) {
    ++stats_.rejected_instructions;
    return InstructionUpdateResult::kVersionRollback;
  }
  if (has_instruction_ && version == instruction_version_) {
    if (text == instruction_text_) {
      ++stats_.instruction_cache_hits;
      return InstructionUpdateResult::kCacheHit;
    }
    ++stats_.rejected_instructions;
    return InstructionUpdateResult::kVersionConflict;
  }

  std::string error;
  if (engine_->SetInstruction(version, text, &error) != EngineResult::kSuccess) {
    ++stats_.rejected_instructions;
    last_error_ = error.empty() ? "engine rejected instruction" : error;
    return InstructionUpdateResult::kEngineFailure;
  }
  instruction_version_ = version;
  instruction_text_ = text;
  has_instruction_ = true;
  ++stats_.accepted_instructions;
  last_error_.clear();
  return InstructionUpdateResult::kAccepted;
}

ProcessResult RuntimeCore::ProcessFrame(
  const RgbFrame & frame, double now_seconds, RuntimeTrajectory * trajectory)
{
  ++stats_.received_frames;
  if (trajectory == nullptr || !has_instruction_) {
    return Reject(RuntimeRejectReason::kMissingInstruction, "instruction is not ready");
  }
  if (!IsFrameValid(frame)) {
    return Reject(RuntimeRejectReason::kInvalidFrame, "frame violates exact RGB contract");
  }
  if (!std::isfinite(now_seconds) || now_seconds < 0.0 ||
    !std::isfinite(frame.stamp_sec) || frame.stamp_sec <= 0.0)
  {
    return Reject(RuntimeRejectReason::kInvalidTime, "frame time is invalid");
  }
  const double age = now_seconds - frame.stamp_sec;
  if (age < -config_.future_tolerance_sec) {
    return Reject(RuntimeRejectReason::kFutureFrame, "frame is future-dated");
  }
  if (age > config_.max_image_age_sec) {
    return Reject(RuntimeRejectReason::kStaleFrame, "frame is stale");
  }

  EngineTrajectory engine_output;
  std::string error;
  const auto started = std::chrono::steady_clock::now();
  const auto result = engine_->Infer(frame, &engine_output, &error);
  const double inference_sec = std::chrono::duration<double>(
    std::chrono::steady_clock::now() - started).count();
  if (result != EngineResult::kSuccess) {
    ++stats_.engine_failures;
    last_reject_reason_ = RuntimeRejectReason::kEngineFailure;
    last_error_ = error.empty() ? "engine inference failed" : error;
    return ProcessResult::kEngineFailure;
  }
  if (!IsOutputValid(engine_output)) {
    return Reject(RuntimeRejectReason::kInvalidOutput, "engine output violates trajectory contract");
  }

  ++sequence_id_;
  trajectory->points = engine_output.points;
  trajectory->image_stamp_sec = frame.stamp_sec;
  trajectory->dt_sec = config_.trajectory_dt_sec;
  trajectory->inference_sec = inference_sec;
  trajectory->sequence_id = sequence_id_;
  trajectory->instruction_version = instruction_version_;
  ++stats_.successful_inferences;
  last_reject_reason_ = RuntimeRejectReason::kNone;
  last_error_.clear();
  return ProcessResult::kSuccess;
}

bool RuntimeCore::IsFrameValid(const RgbFrame & frame) const
{
  return frame.width == kFrameWidth && frame.height == kFrameHeight &&
         frame.stride == kFrameStride && frame.rgb.size() == kFrameBytes;
}

bool RuntimeCore::IsOutputValid(const EngineTrajectory & trajectory) const
{
  for (const auto & point : trajectory.points) {
    if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.yaw)) {
      return false;
    }
  }
  const auto & origin = trajectory.points.front();
  return std::abs(origin.x) <= config_.point0_tolerance &&
         std::abs(origin.y) <= config_.point0_tolerance &&
         std::abs(origin.yaw) <= config_.point0_tolerance;
}

ProcessResult RuntimeCore::Reject(RuntimeRejectReason reason, const std::string & error)
{
  ++stats_.rejected_frames;
  last_reject_reason_ = reason;
  last_error_ = error;
  return ProcessResult::kRejected;
}

RuntimeRejectReason RuntimeCore::LastRejectReason() const {return last_reject_reason_;}
const std::string & RuntimeCore::LastError() const {return last_error_;}
const RuntimeStats & RuntimeCore::Stats() const {return stats_;}
std::string RuntimeCore::EngineName() const {return engine_->Name();}
bool RuntimeCore::HasInstruction() const {return has_instruction_;}
std::uint64_t RuntimeCore::InstructionVersion() const {return instruction_version_;}

const char * ToString(InstructionUpdateResult result)
{
  switch (result) {
    case InstructionUpdateResult::kAccepted: return "accepted";
    case InstructionUpdateResult::kCacheHit: return "cache_hit";
    case InstructionUpdateResult::kInvalid: return "invalid";
    case InstructionUpdateResult::kVersionConflict: return "version_conflict";
    case InstructionUpdateResult::kVersionRollback: return "version_rollback";
    case InstructionUpdateResult::kEngineFailure: return "engine_failure";
  }
  return "unknown";
}

const char * ToString(ProcessResult result)
{
  switch (result) {
    case ProcessResult::kSuccess: return "success";
    case ProcessResult::kRejected: return "rejected";
    case ProcessResult::kEngineFailure: return "engine_failure";
  }
  return "unknown";
}

const char * ToString(RuntimeRejectReason reason)
{
  switch (reason) {
    case RuntimeRejectReason::kNone: return "none";
    case RuntimeRejectReason::kMissingInstruction: return "missing_instruction";
    case RuntimeRejectReason::kInvalidFrame: return "invalid_frame";
    case RuntimeRejectReason::kInvalidTime: return "invalid_time";
    case RuntimeRejectReason::kFutureFrame: return "future_frame";
    case RuntimeRejectReason::kStaleFrame: return "stale_frame";
    case RuntimeRejectReason::kEngineFailure: return "engine_failure";
    case RuntimeRejectReason::kInvalidOutput: return "invalid_output";
  }
  return "unknown";
}

}  // namespace robottrack_runtime
