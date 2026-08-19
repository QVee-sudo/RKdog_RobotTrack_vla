#ifndef COMMAND_SUPERVISOR__SUPERVISOR_CORE_HPP_
#define COMMAND_SUPERVISOR__SUPERVISOR_CORE_HPP_

namespace command_supervisor
{

struct VelocityCommand
{
  double linear_x{0.0};
  double linear_y{0.0};
  double angular_z{0.0};
};

struct SupervisorConfig
{
  double max_linear_x{0.10};
  double max_linear_y{0.0};
  double max_angular_z{0.20};
  double command_timeout{0.20};
};

enum class SupervisorState
{
  kDisabled,
  kAutoReady,
  kManual,
  kEmergencyStop,
  kFaultStop,
};

enum class StopReason
{
  kNone,
  kDisabled,
  kEmergencyStop,
  kRobotUnsafe,
  kMissingCommand,
  kStaleCommand,
  kInvalidCommand,
  kInvalidTime,
};

struct SupervisorDecision
{
  VelocityCommand command{};
  SupervisorState state{SupervisorState::kDisabled};
  StopReason reason{StopReason::kDisabled};
};

class SupervisorCore
{
public:
  explicit SupervisorCore(SupervisorConfig config = {});

  void SetEnabled(bool enabled);
  void SetRobotSafe(bool robot_safe);
  void SetManualSelected(bool manual_selected);

  void TriggerEmergencyStop();
  bool ResetEmergencyStop();
  bool EmergencyStopLatched() const;

  void UpdateAutoCommand(const VelocityCommand & command, double received_at_seconds);
  void UpdateManualCommand(const VelocityCommand & command, double received_at_seconds);

  SupervisorDecision Evaluate(double now_seconds) const;

private:
  struct CommandSnapshot
  {
    VelocityCommand command{};
    double received_at_seconds{0.0};
    bool received{false};
  };

  SupervisorDecision Stop(SupervisorState state, StopReason reason) const;
  SupervisorDecision EvaluateSelected(
    const CommandSnapshot & snapshot,
    SupervisorState selected_state,
    double now_seconds) const;
  VelocityCommand Clamp(const VelocityCommand & command) const;

  SupervisorConfig config_{};
  bool enabled_{false};
  bool robot_safe_{false};
  bool manual_selected_{false};
  bool emergency_stop_latched_{false};
  CommandSnapshot auto_command_{};
  CommandSnapshot manual_command_{};
};

const char * ToString(SupervisorState state);
const char * ToString(StopReason reason);

}  // namespace command_supervisor

#endif  // COMMAND_SUPERVISOR__SUPERVISOR_CORE_HPP_
