#include "trajectory_controller/controller_safety.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>

namespace trajectory_controller
{
namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kTimeComparisonToleranceSec = 1e-9;

bool IsFinitePoint(const TrajectoryPoint & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.yaw);
}

bool IsFiniteOdom(const OdomSample & sample)
{
  return std::isfinite(sample.x) && std::isfinite(sample.y) && std::isfinite(sample.yaw);
}

}  // namespace

double NormalizeAngle(double angle)
{
  if (!std::isfinite(angle)) {
    return angle;
  }
  return std::remainder(angle, 2.0 * kPi);
}

TrajectoryRejectReason ValidateTrajectory(
  const TrajectoryInput & input,
  double now_sec,
  const TrajectoryValidationConfig & config)
{
  if (input.frame_id != config.expected_frame) {
    return TrajectoryRejectReason::kWrongFrame;
  }
  if (!std::isfinite(input.image_stamp_sec) || input.image_stamp_sec <= 0.0 ||
    !std::isfinite(input.result_stamp_sec) || input.result_stamp_sec <= 0.0 ||
    !std::isfinite(now_sec) || now_sec <= 0.0)
  {
    return TrajectoryRejectReason::kInvalidTimestamp;
  }
  if (input.result_stamp_sec < input.image_stamp_sec) {
    return TrajectoryRejectReason::kTimestampOrder;
  }
  if (input.result_stamp_sec > now_sec + config.future_tolerance_sec) {
    return TrajectoryRejectReason::kFutureTimestamp;
  }
  if (!std::isfinite(config.max_result_age_sec) || config.max_result_age_sec < 0.0 ||
    now_sec - input.result_stamp_sec >
    config.max_result_age_sec + kTimeComparisonToleranceSec)
  {
    return TrajectoryRejectReason::kStaleResult;
  }
  if (!std::isfinite(input.dt) || !std::isfinite(config.expected_dt) ||
    !std::isfinite(config.dt_tolerance) || config.dt_tolerance < 0.0 ||
    std::fabs(input.dt - config.expected_dt) > config.dt_tolerance)
  {
    return TrajectoryRejectReason::kInvalidDt;
  }
  for (const auto & point : input.points) {
    if (!IsFinitePoint(point)) {
      return TrajectoryRejectReason::kNonFinitePoint;
    }
  }
  const auto & origin = input.points.front();
  if (!std::isfinite(config.origin_tolerance) || config.origin_tolerance < 0.0 ||
    std::fabs(origin.x) > config.origin_tolerance ||
    std::fabs(origin.y) > config.origin_tolerance ||
    std::fabs(origin.yaw) > config.origin_tolerance)
  {
    return TrajectoryRejectReason::kInvalidOrigin;
  }
  return TrajectoryRejectReason::kNone;
}

const char * ToString(TrajectoryRejectReason reason)
{
  switch (reason) {
    case TrajectoryRejectReason::kNone:
      return "none";
    case TrajectoryRejectReason::kWrongFrame:
      return "wrong_frame";
    case TrajectoryRejectReason::kInvalidTimestamp:
      return "invalid_timestamp";
    case TrajectoryRejectReason::kTimestampOrder:
      return "timestamp_order";
    case TrajectoryRejectReason::kFutureTimestamp:
      return "future_timestamp";
    case TrajectoryRejectReason::kStaleResult:
      return "stale_result";
    case TrajectoryRejectReason::kInvalidDt:
      return "invalid_dt";
    case TrajectoryRejectReason::kNonFinitePoint:
      return "non_finite_point";
    case TrajectoryRejectReason::kInvalidOrigin:
      return "invalid_origin";
    case TrajectoryRejectReason::kResultNotIncreasing:
      return "result_not_increasing";
    case TrajectoryRejectReason::kInstructionRollback:
      return "instruction_rollback";
    case TrajectoryRejectReason::kSequenceNotIncreasing:
      return "sequence_not_increasing";
  }
  return "unknown";
}

TrajectoryRejectReason TrajectoryOrderTracker::Check(const TrajectoryInput & input) const
{
  if (!has_value_) {
    return TrajectoryRejectReason::kNone;
  }
  if (input.result_stamp_sec <= result_stamp_sec_) {
    return TrajectoryRejectReason::kResultNotIncreasing;
  }
  if (input.instruction_version < instruction_version_) {
    return TrajectoryRejectReason::kInstructionRollback;
  }
  if (input.instruction_version == instruction_version_ && input.sequence_id <= sequence_id_) {
    return TrajectoryRejectReason::kSequenceNotIncreasing;
  }
  return TrajectoryRejectReason::kNone;
}

void TrajectoryOrderTracker::Accept(const TrajectoryInput & input)
{
  has_value_ = true;
  result_stamp_sec_ = input.result_stamp_sec;
  sequence_id_ = input.sequence_id;
  instruction_version_ = input.instruction_version;
}

void TrajectoryOrderTracker::Reset()
{
  has_value_ = false;
  result_stamp_sec_ = 0.0;
  sequence_id_ = 0U;
  instruction_version_ = 0U;
}

OdomBuffer::OdomBuffer(std::size_t max_samples, double max_duration_sec)
: max_samples_(max_samples), max_duration_sec_(max_duration_sec)
{
  if (max_samples_ < 2U || !std::isfinite(max_duration_sec_) || max_duration_sec_ <= 0.0) {
    throw std::invalid_argument("odom buffer requires at least two samples and positive duration");
  }
}

OdomAddResult OdomBuffer::Add(const OdomSample & sample)
{
  if (!std::isfinite(sample.stamp_sec) || sample.stamp_sec <= 0.0) {
    return OdomAddResult::kInvalidTimestamp;
  }
  if (!IsFiniteOdom(sample)) {
    return OdomAddResult::kNonFinitePose;
  }
  if (!samples_.empty() && sample.stamp_sec <= samples_.back().stamp_sec) {
    return OdomAddResult::kTimestampNotIncreasing;
  }

  OdomSample normalized = sample;
  normalized.yaw = NormalizeAngle(normalized.yaw);
  samples_.push_back(normalized);

  while (samples_.size() > max_samples_) {
    samples_.pop_front();
  }
  while (samples_.size() > 1U &&
    samples_.back().stamp_sec - samples_.front().stamp_sec > max_duration_sec_)
  {
    samples_.pop_front();
  }
  return OdomAddResult::kAccepted;
}

bool OdomBuffer::SampleAt(double stamp_sec, OdomSample & out) const
{
  if (samples_.empty() || !std::isfinite(stamp_sec) ||
    stamp_sec < samples_.front().stamp_sec || stamp_sec > samples_.back().stamp_sec)
  {
    return false;
  }
  if (stamp_sec == samples_.front().stamp_sec) {
    out = samples_.front();
    return true;
  }
  if (stamp_sec == samples_.back().stamp_sec) {
    out = samples_.back();
    return true;
  }

  const auto after = std::lower_bound(
    samples_.begin(), samples_.end(), stamp_sec,
    [](const OdomSample & sample, double query_stamp) {
      return sample.stamp_sec < query_stamp;
    });
  if (after == samples_.begin() || after == samples_.end()) {
    return false;
  }
  const auto before = std::prev(after);
  const double duration = after->stamp_sec - before->stamp_sec;
  if (duration <= 0.0) {
    return false;
  }
  const double alpha = (stamp_sec - before->stamp_sec) / duration;
  out.stamp_sec = stamp_sec;
  out.x = before->x + alpha * (after->x - before->x);
  out.y = before->y + alpha * (after->y - before->y);
  out.yaw = NormalizeAngle(before->yaw + alpha * NormalizeAngle(after->yaw - before->yaw));
  return IsFiniteOdom(out);
}

bool OdomBuffer::Latest(OdomSample & out) const
{
  if (samples_.empty()) {
    return false;
  }
  out = samples_.back();
  return true;
}

bool OdomBuffer::IsFresh(double now_sec, double timeout_sec) const
{
  if (samples_.empty() || !std::isfinite(now_sec) || !std::isfinite(timeout_sec) ||
    timeout_sec < 0.0 || samples_.back().stamp_sec > now_sec + kTimeComparisonToleranceSec)
  {
    return false;
  }
  return now_sec - samples_.back().stamp_sec <= timeout_sec + kTimeComparisonToleranceSec;
}

bool OdomBuffer::Empty() const
{
  return samples_.empty();
}

std::size_t OdomBuffer::Size() const
{
  return samples_.size();
}

const char * ToString(OdomAddResult result)
{
  switch (result) {
    case OdomAddResult::kAccepted:
      return "accepted";
    case OdomAddResult::kInvalidTimestamp:
      return "invalid_timestamp";
    case OdomAddResult::kNonFinitePose:
      return "non_finite_pose";
    case OdomAddResult::kTimestampNotIncreasing:
      return "timestamp_not_increasing";
  }
  return "unknown";
}

}  // namespace trajectory_controller
