#include "command_supervisor/supervisor_core.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

using command_supervisor::StopReason;
using command_supervisor::SupervisorConfig;
using command_supervisor::SupervisorCore;
using command_supervisor::SupervisorDecision;
using command_supervisor::SupervisorState;
using command_supervisor::VelocityCommand;

void Expect(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void ExpectZero(const SupervisorDecision & decision)
{
  Expect(decision.command.linear_x == 0.0, "linear_x must be zero");
  Expect(decision.command.linear_y == 0.0, "linear_y must be zero");
  Expect(decision.command.angular_z == 0.0, "angular_z must be zero");
}

SupervisorCore ReadyCore()
{
  SupervisorCore core;
  core.SetRobotSafe(true);
  core.SetEnabled(true);
  return core;
}

void TestFailClosedDefaultsAndDisable()
{
  SupervisorCore core;
  auto decision = core.Evaluate(1.0);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kRobotUnsafe, "startup must be robot-unsafe");

  core.SetRobotSafe(true);
  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 1.0);
  decision = core.Evaluate(1.0);
  ExpectZero(decision);
  Expect(decision.state == SupervisorState::kDisabled, "global enable must be required");
}

void TestAutoCommandClampsToFinalLimits()
{
  auto core = ReadyCore();
  core.UpdateAutoCommand({1.0, 0.5, -1.0}, 10.0);
  const auto decision = core.Evaluate(10.1);
  Expect(decision.state == SupervisorState::kAutoReady, "auto command must be selected");
  Expect(decision.reason == StopReason::kNone, "valid auto command must have no stop reason");
  Expect(decision.command.linear_x == 0.10, "linear_x clamp mismatch");
  Expect(decision.command.linear_y == 0.0, "default lateral limit must force zero");
  Expect(decision.command.angular_z == -0.20, "angular_z clamp mismatch");
}

void TestMissingStaleAndFutureCommandsStop()
{
  auto core = ReadyCore();
  auto decision = core.Evaluate(1.0);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kMissingCommand, "missing command reason mismatch");

  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 1.0);
  decision = core.Evaluate(1.2);
  Expect(decision.reason == StopReason::kNone, "command must remain valid at timeout boundary");

  decision = core.Evaluate(1.201);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kStaleCommand, "stale command reason mismatch");

  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 2.0);
  decision = core.Evaluate(1.9);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kInvalidTime, "future command must be rejected");
}

void TestNonFiniteCommandStopsAndRecovers()
{
  auto core = ReadyCore();
  core.UpdateAutoCommand(
    {std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}, 3.0);
  auto decision = core.Evaluate(3.0);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kInvalidCommand, "NaN must be rejected");

  core.UpdateAutoCommand({0.02, 0.0, 0.03}, 3.1);
  decision = core.Evaluate(3.1);
  Expect(decision.reason == StopReason::kNone, "fresh valid command must recover");
  Expect(decision.command.linear_x == 0.02, "recovered command mismatch");
}

void TestManualPriorityAndNoUnsafeFallback()
{
  auto core = ReadyCore();
  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 5.0);
  core.UpdateManualCommand({-0.03, 0.0, -0.04}, 5.0);
  core.SetManualSelected(true);

  auto decision = core.Evaluate(5.1);
  Expect(decision.state == SupervisorState::kManual, "manual must override auto");
  Expect(decision.command.linear_x == -0.03, "manual command mismatch");

  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 5.25);
  decision = core.Evaluate(5.3);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kStaleCommand, "stale manual must stop");
  Expect(decision.state == SupervisorState::kFaultStop, "stale manual must not fall back to auto");
}

void TestEmergencyStopLatchesAndResetsOnlyWhenSafe()
{
  auto core = ReadyCore();
  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 7.0);
  core.TriggerEmergencyStop();

  auto decision = core.Evaluate(7.0);
  ExpectZero(decision);
  Expect(decision.state == SupervisorState::kEmergencyStop, "emergency stop state mismatch");
  Expect(core.EmergencyStopLatched(), "emergency stop must latch");

  core.SetRobotSafe(false);
  Expect(!core.ResetEmergencyStop(), "unsafe robot must block emergency reset");
  Expect(core.EmergencyStopLatched(), "failed reset must preserve latch");

  core.SetRobotSafe(true);
  Expect(core.ResetEmergencyStop(), "safe explicit reset must succeed");
  Expect(!core.EmergencyStopLatched(), "successful reset must clear latch");
  decision = core.Evaluate(7.0);
  ExpectZero(decision);
  Expect(decision.state == SupervisorState::kDisabled, "reset must return to disabled");
}

void TestRobotUnsafeOverridesMotion()
{
  auto core = ReadyCore();
  core.UpdateAutoCommand({0.05, 0.0, 0.05}, 9.0);
  core.SetRobotSafe(false);
  const auto decision = core.Evaluate(9.0);
  ExpectZero(decision);
  Expect(decision.reason == StopReason::kRobotUnsafe, "robot safety must override motion");
}

void TestInvalidConfigurationIsRejected()
{
  bool threw = false;
  try {
    SupervisorConfig config;
    config.command_timeout = 0.0;
    SupervisorCore core(config);
    static_cast<void>(core);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  Expect(threw, "zero timeout configuration must be rejected");
}

}  // namespace

int main()
{
  const std::vector<std::pair<std::string, std::function<void()>>> tests{
    {"fail_closed_defaults_and_disable", TestFailClosedDefaultsAndDisable},
    {"auto_command_clamps_to_final_limits", TestAutoCommandClampsToFinalLimits},
    {"missing_stale_and_future_commands_stop", TestMissingStaleAndFutureCommandsStop},
    {"non_finite_command_stops_and_recovers", TestNonFiniteCommandStopsAndRecovers},
    {"manual_priority_and_no_unsafe_fallback", TestManualPriorityAndNoUnsafeFallback},
    {"emergency_stop_latches_and_resets_only_when_safe", TestEmergencyStopLatchesAndResetsOnlyWhenSafe},
    {"robot_unsafe_overrides_motion", TestRobotUnsafeOverridesMotion},
    {"invalid_configuration_is_rejected", TestInvalidConfigurationIsRejected},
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

  if (failures != 0) {
    std::cerr << failures << " test(s) failed\n";
    return 1;
  }
  std::cout << tests.size() << " test(s) passed\n";
  return 0;
}
