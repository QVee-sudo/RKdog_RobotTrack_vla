#include "command_supervisor/supervisor_core.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace command_supervisor
{
namespace
{

bool IsFinite(const VelocityCommand & command)
{
  return std::isfinite(command.linear_x) &&
         std::isfinite(command.linear_y) &&
         std::isfinite(command.angular_z);
}

void ValidateConfig(const SupervisorConfig & config)
{
  if (!std::isfinite(config.max_linear_x) || config.max_linear_x <= 0.0) {
    throw std::invalid_argument("max_linear_x must be finite and positive");
  }
  if (!std::isfinite(config.max_linear_y) || config.max_linear_y < 0.0) {
    throw std::invalid_argument("max_linear_y must be finite and non-negative");
  }
  if (!std::isfinite(config.max_angular_z) || config.max_angular_z <= 0.0) {
    throw std::invalid_argument("max_angular_z must be finite and positive");
  }
  if (!std::isfinite(config.command_timeout) || config.command_timeout <= 0.0) {
    throw std::invalid_argument("command_timeout must be finite and positive");
  }
}

}  // namespace

SupervisorCore::SupervisorCore(SupervisorConfig config)
: config_(config)
{
  ValidateConfig(config_);
}

void SupervisorCore::SetEnabled(bool enabled)
{
  enabled_ = enabled;
}

void SupervisorCore::SetRobotSafe(bool robot_safe)
{
  robot_safe_ = robot_safe;
}

void SupervisorCore::SetManualSelected(bool manual_selected)
{
  manual_selected_ = manual_selected;
}

void SupervisorCore::TriggerEmergencyStop()
{
  emergency_stop_latched_ = true;
}

bool SupervisorCore::ResetEmergencyStop()
{
  if (!robot_safe_) {
    return false;
  }
  emergency_stop_latched_ = false;
  enabled_ = false;
  return true;
}

bool SupervisorCore::EmergencyStopLatched() const
{
  return emergency_stop_latched_;
}

void SupervisorCore::UpdateAutoCommand(
  const VelocityCommand & command,
  double received_at_seconds)
{
  auto_command_.command = command;
  auto_command_.received_at_seconds = received_at_seconds;
  auto_command_.received = true;
}

void SupervisorCore::UpdateManualCommand(
  const VelocityCommand & command,
  double received_at_seconds)
{
  manual_command_.command = command;
  manual_command_.received_at_seconds = received_at_seconds;
  manual_command_.received = true;
}

SupervisorDecision SupervisorCore::Evaluate(double now_seconds) const
{
  if (emergency_stop_latched_) {
    return Stop(SupervisorState::kEmergencyStop, StopReason::kEmergencyStop);
  }
  if (!robot_safe_) {
    return Stop(SupervisorState::kFaultStop, StopReason::kRobotUnsafe);
  }
  if (!enabled_) {
    return Stop(SupervisorState::kDisabled, StopReason::kDisabled);
  }
  if (manual_selected_) {
    return EvaluateSelected(manual_command_, SupervisorState::kManual, now_seconds);
  }
  return EvaluateSelected(auto_command_, SupervisorState::kAutoReady, now_seconds);
}

SupervisorDecision SupervisorCore::Stop(
  SupervisorState state,
  StopReason reason) const
{
  return SupervisorDecision{VelocityCommand{}, state, reason};
}

SupervisorDecision SupervisorCore::EvaluateSelected(
  const CommandSnapshot & snapshot,
  SupervisorState selected_state,
  double now_seconds) const
{
  if (!std::isfinite(now_seconds) || now_seconds < 0.0 ||
    !std::isfinite(snapshot.received_at_seconds) || snapshot.received_at_seconds < 0.0)
  {
    return Stop(SupervisorState::kFaultStop, StopReason::kInvalidTime);
  }
  if (!snapshot.received) {
    return Stop(SupervisorState::kFaultStop, StopReason::kMissingCommand);
  }

  const double age = now_seconds - snapshot.received_at_seconds;
  if (age < 0.0) {
    return Stop(SupervisorState::kFaultStop, StopReason::kInvalidTime);
  }
  if (age > config_.command_timeout) {
    return Stop(SupervisorState::kFaultStop, StopReason::kStaleCommand);
  }
  if (!IsFinite(snapshot.command)) {
    return Stop(SupervisorState::kFaultStop, StopReason::kInvalidCommand);
  }

  return SupervisorDecision{Clamp(snapshot.command), selected_state, StopReason::kNone};
}

VelocityCommand SupervisorCore::Clamp(const VelocityCommand & command) const
{
  return VelocityCommand{
    std::clamp(command.linear_x, -config_.max_linear_x, config_.max_linear_x),
    std::clamp(command.linear_y, -config_.max_linear_y, config_.max_linear_y),
    std::clamp(command.angular_z, -config_.max_angular_z, config_.max_angular_z),
  };
}

const char * ToString(SupervisorState state)
{
  switch (state) {
    case SupervisorState::kDisabled:
      return "disabled";
    case SupervisorState::kAutoReady:
      return "auto_ready";
    case SupervisorState::kManual:
      return "manual";
    case SupervisorState::kEmergencyStop:
      return "emergency_stop";
    case SupervisorState::kFaultStop:
      return "fault_stop";
  }
  return "unknown";
}

const char * ToString(StopReason reason)
{
  switch (reason) {
    case StopReason::kNone:
      return "none";
    case StopReason::kDisabled:
      return "disabled";
    case StopReason::kEmergencyStop:
      return "emergency_stop";
    case StopReason::kRobotUnsafe:
      return "robot_unsafe";
    case StopReason::kMissingCommand:
      return "missing_command";
    case StopReason::kStaleCommand:
      return "stale_command";
    case StopReason::kInvalidCommand:
      return "invalid_command";
    case StopReason::kInvalidTime:
      return "invalid_time";
  }
  return "unknown";
}

}  // namespace command_supervisor
