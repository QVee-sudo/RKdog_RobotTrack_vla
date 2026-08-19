#include "robottrack_runtime/runtime_core.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <string>

namespace
{

using robottrack_runtime::EngineResult;
using robottrack_runtime::EngineTrajectory;
using robottrack_runtime::InferenceEngine;
using robottrack_runtime::InstructionUpdateResult;
using robottrack_runtime::ProcessResult;
using robottrack_runtime::RgbFrame;
using robottrack_runtime::RuntimeCore;
using robottrack_runtime::RuntimeRejectReason;
using robottrack_runtime::RuntimeTrajectory;

class FakeEngine final : public InferenceEngine
{
public:
  EngineResult SetInstruction(
    std::uint64_t version, const std::string & text, std::string * error) override
  {
    ++set_instruction_calls;
    if (fail_instruction) {
      *error = "injected instruction failure";
      return EngineResult::kFailure;
    }
    version_ = version;
    text_ = text;
    return EngineResult::kSuccess;
  }

  EngineResult Infer(
    const RgbFrame &, EngineTrajectory * trajectory, std::string * error) override
  {
    ++infer_calls;
    if (fail_inference) {
      *error = "injected inference failure";
      return EngineResult::kFailure;
    }
    for (std::size_t i = 0; i < trajectory->points.size(); ++i) {
      trajectory->points[i].x = 0.2 * static_cast<double>(i);
      trajectory->points[i].y = 0.0;
      trajectory->points[i].yaw = 0.0;
    }
    if (non_finite_output) {
      trajectory->points[4].yaw = std::numeric_limits<double>::quiet_NaN();
    }
    if (bad_origin) {
      trajectory->points[0].x = 0.1;
    }
    ++successful_history_advances;
    return EngineResult::kSuccess;
  }

  void ResetHistory() override {successful_history_advances = 0;}
  std::string Name() const override {return "fake";}

  bool fail_instruction{false};
  bool fail_inference{false};
  bool non_finite_output{false};
  bool bad_origin{false};
  int set_instruction_calls{0};
  int infer_calls{0};
  int successful_history_advances{0};
  std::uint64_t version_{0};
  std::string text_;
};

RgbFrame ValidFrame(double stamp = 10.0)
{
  RgbFrame frame;
  frame.width = 384;
  frame.height = 384;
  frame.stride = 384 * 3;
  frame.stamp_sec = stamp;
  frame.rgb.assign(384 * 384 * 3, 7U);
  return frame;
}

bool Expect(bool condition, const char * message)
{
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    return false;
  }
  return true;
}

bool TestAc101ReplaceableEngineAndSequence()
{
  auto engine = std::make_unique<FakeEngine>();
  auto * engine_probe = engine.get();
  RuntimeCore core(std::move(engine));
  RuntimeTrajectory output;

  bool ok = true;
  ok &= Expect(
    core.SetInstruction(1, "follow the person") == InstructionUpdateResult::kAccepted,
    "AC-101 instruction must be accepted");
  ok &= Expect(
    core.ProcessFrame(ValidFrame(), 10.1, &output) == ProcessResult::kSuccess,
    "AC-101 valid frame must produce a trajectory");
  ok &= Expect(output.sequence_id == 1 && output.instruction_version == 1,
    "AC-101 output identity must be populated");
  ok &= Expect(
    std::abs(output.points[7].x - 1.4) < 1e-12,
    "AC-101 output must come from injected engine");
  ok &= Expect(engine_probe->infer_calls == 1, "AC-101 engine must be called once");
  ok &= Expect(core.EngineName() == "fake", "AC-101 backend identity must remain observable");
  return ok;
}

bool TestAc102InstructionCoherenceAndRecovery()
{
  auto engine = std::make_unique<FakeEngine>();
  auto * engine_probe = engine.get();
  RuntimeCore core(std::move(engine));
  RuntimeTrajectory output;

  bool ok = true;
  ok &= Expect(core.SetInstruction(4, "go forward") == InstructionUpdateResult::kAccepted,
    "AC-102 first instruction must be accepted");
  ok &= Expect(core.SetInstruction(4, "go forward") == InstructionUpdateResult::kCacheHit,
    "AC-102 identical instruction must be a cache hit");
  ok &= Expect(engine_probe->set_instruction_calls == 1,
    "AC-102 cache hit must not retokenize");
  ok &= Expect(core.SetInstruction(4, "turn") == InstructionUpdateResult::kVersionConflict,
    "AC-102 same version with changed text must fail");
  ok &= Expect(core.SetInstruction(3, "old") == InstructionUpdateResult::kVersionRollback,
    "AC-102 rollback must fail");

  auto frame = ValidFrame();
  frame.width = 383;
  ok &= Expect(core.ProcessFrame(frame, 10.1, &output) == ProcessResult::kRejected,
    "AC-102 invalid RGB contract must fail");
  ok &= Expect(core.LastRejectReason() == RuntimeRejectReason::kInvalidFrame,
    "AC-102 invalid RGB reason must be observable");
  ok &= Expect(core.Stats().successful_inferences == 0,
    "AC-102 rejected input must not increment sequence");

  engine_probe->fail_inference = true;
  ok &= Expect(core.ProcessFrame(ValidFrame(), 10.1, &output) == ProcessResult::kEngineFailure,
    "AC-102 engine failure must propagate");
  ok &= Expect(core.Stats().successful_inferences == 0,
    "AC-102 failed inference must not increment sequence");

  engine_probe->fail_inference = false;
  engine_probe->non_finite_output = true;
  ok &= Expect(core.ProcessFrame(ValidFrame(), 10.1, &output) == ProcessResult::kRejected,
    "AC-102 NaN output must fail");
  ok &= Expect(core.LastRejectReason() == RuntimeRejectReason::kInvalidOutput,
    "AC-102 NaN output reason must be observable");

  engine_probe->non_finite_output = false;
  ok &= Expect(core.ProcessFrame(ValidFrame(), 10.1, &output) == ProcessResult::kSuccess,
    "AC-102 core must recover after failures");
  ok &= Expect(output.sequence_id == 1, "AC-102 first success must remain sequence 1");
  return ok;
}

bool TestAc102TimeAndOutputContract()
{
  auto engine = std::make_unique<FakeEngine>();
  auto * engine_probe = engine.get();
  RuntimeCore core(std::move(engine));
  RuntimeTrajectory output;
  core.SetInstruction(1, "move");

  bool ok = true;
  ok &= Expect(core.ProcessFrame(ValidFrame(8.0), 10.0, &output) == ProcessResult::kRejected,
    "AC-102 stale frame must fail");
  ok &= Expect(core.LastRejectReason() == RuntimeRejectReason::kStaleFrame,
    "AC-102 stale reason must be observable");
  ok &= Expect(core.ProcessFrame(ValidFrame(10.2), 10.0, &output) == ProcessResult::kRejected,
    "AC-102 future frame must fail");
  engine_probe->bad_origin = true;
  ok &= Expect(core.ProcessFrame(ValidFrame(), 10.1, &output) == ProcessResult::kRejected,
    "AC-102 non-origin P0 must fail");
  ok &= Expect(core.Stats().successful_inferences == 0,
    "AC-102 all contract failures preserve sequence");
  return ok;
}

}  // namespace

int main()
{
  int failed = 0;
  failed += TestAc101ReplaceableEngineAndSequence() ? 0 : 1;
  failed += TestAc102InstructionCoherenceAndRecovery() ? 0 : 1;
  failed += TestAc102TimeAndOutputContract() ? 0 : 1;
  if (failed == 0) {
    std::cout << "3 runtime core tests passed\n";
  }
  return failed == 0 ? 0 : 1;
}
