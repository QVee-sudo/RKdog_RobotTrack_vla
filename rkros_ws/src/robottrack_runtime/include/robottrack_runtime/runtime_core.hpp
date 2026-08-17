#ifndef ROBOTTRACK_RUNTIME__RUNTIME_CORE_HPP_
#define ROBOTTRACK_RUNTIME__RUNTIME_CORE_HPP_

#include "robottrack_runtime/engine.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace robottrack_runtime
{

struct RuntimeConfig
{
  double max_image_age_sec{1.0};
  double future_tolerance_sec{0.05};
  double trajectory_dt_sec{0.1};
  double point0_tolerance{1.0e-6};
};

enum class InstructionUpdateResult
{
  kAccepted,
  kCacheHit,
  kInvalid,
  kVersionConflict,
  kVersionRollback,
  kEngineFailure,
};

enum class ProcessResult
{
  kSuccess,
  kRejected,
  kEngineFailure,
};

enum class RuntimeRejectReason
{
  kNone,
  kMissingInstruction,
  kInvalidFrame,
  kInvalidTime,
  kFutureFrame,
  kStaleFrame,
  kEngineFailure,
  kInvalidOutput,
};

struct RuntimeTrajectory
{
  std::array<EngineTrajectoryPoint, kTrajectoryPoints> points{};
  double image_stamp_sec{0.0};
  double dt_sec{0.1};
  double inference_sec{0.0};
  std::uint64_t sequence_id{0};
  std::uint64_t instruction_version{0};
};

struct RuntimeStats
{
  std::uint64_t accepted_instructions{0};
  std::uint64_t instruction_cache_hits{0};
  std::uint64_t rejected_instructions{0};
  std::uint64_t received_frames{0};
  std::uint64_t rejected_frames{0};
  std::uint64_t engine_failures{0};
  std::uint64_t successful_inferences{0};
};

class RuntimeCore
{
public:
  explicit RuntimeCore(
    std::unique_ptr<InferenceEngine> engine,
    RuntimeConfig config = {});

  InstructionUpdateResult SetInstruction(std::uint64_t version, const std::string & text);
  ProcessResult ProcessFrame(
    const RgbFrame & frame,
    double now_seconds,
    RuntimeTrajectory * trajectory);

  RuntimeRejectReason LastRejectReason() const;
  const std::string & LastError() const;
  const RuntimeStats & Stats() const;
  std::string EngineName() const;
  bool HasInstruction() const;
  std::uint64_t InstructionVersion() const;

private:
  bool IsFrameValid(const RgbFrame & frame) const;
  bool IsOutputValid(const EngineTrajectory & trajectory) const;
  ProcessResult Reject(RuntimeRejectReason reason, const std::string & error);

  std::unique_ptr<InferenceEngine> engine_;
  RuntimeConfig config_{};
  RuntimeStats stats_{};
  std::uint64_t instruction_version_{0};
  std::string instruction_text_;
  std::uint64_t sequence_id_{0};
  RuntimeRejectReason last_reject_reason_{RuntimeRejectReason::kNone};
  std::string last_error_;
  bool has_instruction_{false};
};

const char * ToString(InstructionUpdateResult result);
const char * ToString(ProcessResult result);
const char * ToString(RuntimeRejectReason reason);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__RUNTIME_CORE_HPP_
