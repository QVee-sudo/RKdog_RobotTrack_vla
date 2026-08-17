#include "trajectory_controller/controller_safety.hpp"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace tc = trajectory_controller;

namespace
{

constexpr double kPi = 3.14159265358979323846;

void Expect(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void ExpectNear(double actual, double expected, double tolerance, const std::string & message)
{
  if (std::fabs(actual - expected) > tolerance) {
    throw std::runtime_error(message);
  }
}

tc::TrajectoryInput ValidTrajectory()
{
  tc::TrajectoryInput input;
  input.frame_id = "base_link";
  input.image_stamp_sec = 10.0;
  input.result_stamp_sec = 10.3;
  input.dt = 0.1;
  input.sequence_id = 1U;
  input.instruction_version = 1U;
  for (std::size_t i = 1U; i < input.points.size(); ++i) {
    input.points[i].x = static_cast<double>(i) * 0.05;
    input.points[i].y = static_cast<double>(i) * 0.01;
    input.points[i].yaw = static_cast<double>(i) * 0.02;
  }
  return input;
}

void TestValidTrajectoryAndContractRejections()
{
  const tc::TrajectoryValidationConfig config;
  auto input = ValidTrajectory();
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kNone,
    "valid trajectory rejected");

  input.frame_id = "odom";
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kWrongFrame,
    "wrong frame accepted");
  input = ValidTrajectory();
  input.dt = 0.11;
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kInvalidDt,
    "wrong dt accepted");
  input = ValidTrajectory();
  input.points.front().x = 1e-3;
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kInvalidOrigin,
    "non-origin P0 accepted");
}

void TestTrajectoryTimestampRejections()
{
  const tc::TrajectoryValidationConfig config;
  auto input = ValidTrajectory();
  input.image_stamp_sec = 0.0;
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kInvalidTimestamp,
    "zero image timestamp accepted");
  input = ValidTrajectory();
  input.result_stamp_sec = 9.9;
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kTimestampOrder,
    "result before image accepted");
  input = ValidTrajectory();
  input.result_stamp_sec = 10.5;
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kFutureTimestamp,
    "future result accepted");
  input = ValidTrajectory();
  Expect(
    tc::ValidateTrajectory(input, 10.8, config) == tc::TrajectoryRejectReason::kNone,
    "result at timeout boundary rejected");
  input = ValidTrajectory();
  Expect(
    tc::ValidateTrajectory(input, 10.9, config) == tc::TrajectoryRejectReason::kStaleResult,
    "stale result accepted");
}

void TestTrajectoryNonFiniteRejections()
{
  const tc::TrajectoryValidationConfig config;
  auto input = ValidTrajectory();
  input.points[3].yaw = std::numeric_limits<double>::quiet_NaN();
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kNonFinitePoint,
    "NaN point accepted");
  input = ValidTrajectory();
  input.points[7].x = std::numeric_limits<double>::infinity();
  Expect(
    tc::ValidateTrajectory(input, 10.4, config) == tc::TrajectoryRejectReason::kNonFinitePoint,
    "infinite point accepted");
}

void TestTrajectoryOrdering()
{
  tc::TrajectoryOrderTracker tracker;
  auto first = ValidTrajectory();
  Expect(tracker.Check(first) == tc::TrajectoryRejectReason::kNone, "first input rejected");
  tracker.Accept(first);

  auto duplicate_sequence = first;
  duplicate_sequence.result_stamp_sec += 0.1;
  Expect(
    tracker.Check(duplicate_sequence) == tc::TrajectoryRejectReason::kSequenceNotIncreasing,
    "duplicate sequence accepted");

  auto next = duplicate_sequence;
  next.sequence_id += 1U;
  Expect(tracker.Check(next) == tc::TrajectoryRejectReason::kNone, "next sequence rejected");
  tracker.Accept(next);

  auto new_instruction = next;
  new_instruction.result_stamp_sec += 0.1;
  new_instruction.instruction_version += 1U;
  new_instruction.sequence_id = 0U;
  Expect(
    tracker.Check(new_instruction) == tc::TrajectoryRejectReason::kNone,
    "new instruction sequence reset rejected");
  tracker.Accept(new_instruction);

  auto rollback = new_instruction;
  rollback.result_stamp_sec += 0.1;
  rollback.instruction_version -= 1U;
  rollback.sequence_id = 100U;
  Expect(
    tracker.Check(rollback) == tc::TrajectoryRejectReason::kInstructionRollback,
    "instruction rollback accepted");

  auto old_result = new_instruction;
  old_result.instruction_version += 1U;
  old_result.result_stamp_sec -= 0.1;
  Expect(
    tracker.Check(old_result) == tc::TrajectoryRejectReason::kResultNotIncreasing,
    "old result timestamp accepted");
}

void TestOdomRejectsInvalidAndOutOfOrderSamples()
{
  tc::OdomBuffer buffer(10U, 3.0);
  Expect(
    buffer.Add({1.0, 0.0, 0.0, 0.0}) == tc::OdomAddResult::kAccepted,
    "valid odom rejected");
  Expect(
    buffer.Add({1.0, 1.0, 0.0, 0.0}) == tc::OdomAddResult::kTimestampNotIncreasing,
    "duplicate odom timestamp accepted");
  Expect(
    buffer.Add({0.5, 1.0, 0.0, 0.0}) == tc::OdomAddResult::kTimestampNotIncreasing,
    "out-of-order odom accepted");
  Expect(
    buffer.Add({2.0, std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}) ==
    tc::OdomAddResult::kNonFinitePose,
    "NaN odom accepted");
  Expect(buffer.Size() == 1U, "rejected odom changed buffer");
}

void TestOdomStrictRangeAndInterpolation()
{
  tc::OdomBuffer buffer(10U, 3.0);
  Expect(buffer.Add({1.0, 0.0, 2.0, kPi - 0.1}) == tc::OdomAddResult::kAccepted, "add 1");
  Expect(buffer.Add({2.0, 2.0, 4.0, -kPi + 0.1}) == tc::OdomAddResult::kAccepted, "add 2");

  tc::OdomSample sample;
  Expect(!buffer.SampleAt(0.999, sample), "query before buffer was clamped");
  Expect(!buffer.SampleAt(2.001, sample), "query after buffer was clamped");
  Expect(buffer.SampleAt(1.5, sample), "in-range interpolation failed");
  ExpectNear(sample.x, 1.0, 1e-12, "x interpolation incorrect");
  ExpectNear(sample.y, 3.0, 1e-12, "y interpolation incorrect");
  ExpectNear(std::fabs(sample.yaw), kPi, 1e-12, "yaw did not follow shortest arc");
}

void TestOdomPruningAndFreshness()
{
  tc::OdomBuffer buffer(3U, 1.5);
  Expect(buffer.Add({1.0, 0.0, 0.0, 0.0}) == tc::OdomAddResult::kAccepted, "add 1");
  Expect(buffer.Add({2.0, 0.0, 0.0, 0.0}) == tc::OdomAddResult::kAccepted, "add 2");
  Expect(buffer.Add({3.0, 0.0, 0.0, 0.0}) == tc::OdomAddResult::kAccepted, "add 3");
  Expect(buffer.Size() == 2U, "duration pruning failed");
  Expect(buffer.IsFresh(3.2, 0.2), "timeout boundary should be fresh");
  Expect(!buffer.IsFresh(3.200001, 0.2), "stale odom accepted");
  Expect(!buffer.IsFresh(2.9, 0.2), "future odom accepted");
}

void TestInvalidOdomConfiguration()
{
  bool threw = false;
  try {
    const tc::OdomBuffer invalid(1U, 1.0);
    static_cast<void>(invalid);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  Expect(threw, "one-sample buffer configuration accepted");
}

}  // namespace

int main()
{
  const std::vector<std::pair<std::string, std::function<void()>>> tests{
    {"valid_trajectory_and_contract_rejections", TestValidTrajectoryAndContractRejections},
    {"trajectory_timestamp_rejections", TestTrajectoryTimestampRejections},
    {"trajectory_non_finite_rejections", TestTrajectoryNonFiniteRejections},
    {"trajectory_ordering", TestTrajectoryOrdering},
    {"odom_rejects_invalid_and_out_of_order_samples", TestOdomRejectsInvalidAndOutOfOrderSamples},
    {"odom_strict_range_and_interpolation", TestOdomStrictRangeAndInterpolation},
    {"odom_pruning_and_freshness", TestOdomPruningAndFreshness},
    {"invalid_odom_configuration", TestInvalidOdomConfiguration},
  };

  int failures = 0;
  for (const auto & test : tests) {
    try {
      test.second();
      std::cout << "[PASS] " << test.first << '\n';
    } catch (const std::exception & error) {
      ++failures;
      std::cerr << "[FAIL] " << test.first << ": " << error.what() << '\n';
    }
  }
  std::cout << tests.size() - static_cast<std::size_t>(failures) << "/" << tests.size()
            << " test(s) passed\n";
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
