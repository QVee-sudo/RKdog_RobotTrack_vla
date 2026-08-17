#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>

namespace trajectory_controller
{

constexpr std::size_t kTrajectoryPointCount = 8U;

struct TrajectoryPoint
{
  double x{0.0};
  double y{0.0};
  double yaw{0.0};
};

struct TrajectoryInput
{
  std::string frame_id;
  double image_stamp_sec{0.0};
  double result_stamp_sec{0.0};
  double dt{0.0};
  std::array<TrajectoryPoint, kTrajectoryPointCount> points{};
  std::uint64_t sequence_id{0U};
  std::uint64_t instruction_version{0U};
};

struct TrajectoryValidationConfig
{
  std::string expected_frame{"base_link"};
  double expected_dt{0.1};
  double dt_tolerance{1e-6};
  double origin_tolerance{1e-6};
  double max_result_age_sec{0.5};
  double future_tolerance_sec{1e-6};
};

enum class TrajectoryRejectReason
{
  kNone,
  kWrongFrame,
  kInvalidTimestamp,
  kTimestampOrder,
  kFutureTimestamp,
  kStaleResult,
  kInvalidDt,
  kNonFinitePoint,
  kInvalidOrigin,
  kResultNotIncreasing,
  kInstructionRollback,
  kSequenceNotIncreasing,
};

TrajectoryRejectReason ValidateTrajectory(
  const TrajectoryInput & input,
  double now_sec,
  const TrajectoryValidationConfig & config = {});

const char * ToString(TrajectoryRejectReason reason);

class TrajectoryOrderTracker
{
public:
  TrajectoryRejectReason Check(const TrajectoryInput & input) const;
  void Accept(const TrajectoryInput & input);
  void Reset();

private:
  bool has_value_{false};
  double result_stamp_sec_{0.0};
  std::uint64_t sequence_id_{0U};
  std::uint64_t instruction_version_{0U};
};

struct OdomSample
{
  double stamp_sec{0.0};
  double x{0.0};
  double y{0.0};
  double yaw{0.0};
};

enum class OdomAddResult
{
  kAccepted,
  kInvalidTimestamp,
  kNonFinitePose,
  kTimestampNotIncreasing,
};

const char * ToString(OdomAddResult result);

class OdomBuffer
{
public:
  OdomBuffer(std::size_t max_samples, double max_duration_sec);

  OdomAddResult Add(const OdomSample & sample);
  bool SampleAt(double stamp_sec, OdomSample & out) const;
  bool Latest(OdomSample & out) const;
  bool IsFresh(double now_sec, double timeout_sec) const;
  bool Empty() const;
  std::size_t Size() const;

private:
  std::size_t max_samples_;
  double max_duration_sec_;
  std::deque<OdomSample> samples_;
};

double NormalizeAngle(double angle);

}  // namespace trajectory_controller
