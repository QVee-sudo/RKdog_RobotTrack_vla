#include "command_supervisor/supervisor_core.hpp"

#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>

#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "diagnostic_msgs/msg/diagnostic_status.hpp"
#include "diagnostic_msgs/msg/key_value.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/bool.hpp"
#include "std_srvs/srv/set_bool.hpp"
#include "std_srvs/srv/trigger.hpp"

namespace command_supervisor
{
namespace
{

double SteadyNowSeconds()
{
  return std::chrono::duration<double>(
    std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool IsFinite(const geometry_msgs::msg::Twist & message)
{
  return std::isfinite(message.linear.x) && std::isfinite(message.linear.y) &&
         std::isfinite(message.linear.z) && std::isfinite(message.angular.x) &&
         std::isfinite(message.angular.y) && std::isfinite(message.angular.z);
}

diagnostic_msgs::msg::KeyValue KeyValue(const std::string & key, const std::string & value)
{
  diagnostic_msgs::msg::KeyValue result;
  result.key = key;
  result.value = value;
  return result;
}

}  // namespace

class CommandSupervisorNode final : public rclcpp::Node
{
public:
  CommandSupervisorNode()
  : Node("command_supervisor"),
    handle_deadband_(declare_parameter<double>("handle_deadband", 0.05)),
    publish_rate_hz_(declare_parameter<double>("publish_rate_hz", 20.0)),
    core_(LoadConfig())
  {
    if (!std::isfinite(handle_deadband_) || handle_deadband_ < 0.0) {
      throw std::invalid_argument("handle_deadband must be finite and non-negative");
    }
    if (!std::isfinite(publish_rate_hz_) || publish_rate_hz_ <= 0.0) {
      throw std::invalid_argument("publish_rate_hz must be finite and positive");
    }

    const auto motion_qos = rclcpp::QoS(rclcpp::KeepLast(1)).best_effort().durability_volatile();
    command_publisher_ = create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", motion_qos);
    status_publisher_ = create_publisher<diagnostic_msgs::msg::DiagnosticArray>(
      "/robottrack/supervisor_status", rclcpp::QoS(10));

    auto_subscription_ = create_subscription<geometry_msgs::msg::Twist>(
      "/robottrack/cmd_vel_raw", motion_qos,
      [this](geometry_msgs::msg::Twist::ConstSharedPtr message) {
        core_.UpdateAutoCommand(
          VelocityCommand{message->linear.x, message->linear.y, message->angular.z},
          SteadyNowSeconds());
      });
    robot_safe_subscription_ = create_subscription<std_msgs::msg::Bool>(
      "/robottrack/robot_safe", rclcpp::QoS(10),
      [this](std_msgs::msg::Bool::ConstSharedPtr message) {
        robot_safe_ = message->data;
        core_.SetRobotSafe(robot_safe_);
        if (!robot_safe_) {
          DisableAutonomy();
        }
      });
    emergency_stop_subscription_ = create_subscription<std_msgs::msg::Bool>(
      "/robottrack/emergency_stop", rclcpp::QoS(10),
      [this](std_msgs::msg::Bool::ConstSharedPtr message) {
        if (message->data) {
          core_.TriggerEmergencyStop();
          DisableAutonomy();
        }
      });
    handle_subscription_ = create_subscription<geometry_msgs::msg::Twist>(
      "/handle_state", motion_qos,
      [this](geometry_msgs::msg::Twist::ConstSharedPtr message) {
        handle_active_ = !IsFinite(*message) ||
          std::abs(message->linear.x) > handle_deadband_ ||
          std::abs(message->linear.y) > handle_deadband_ ||
          std::abs(message->angular.z) > handle_deadband_;
        if (handle_active_) {
          manual_takeover_latched_ = true;
          DisableAutonomy();
        }
      });

    enable_service_ = create_service<std_srvs::srv::SetBool>(
      "/robottrack/enable",
      [this](const std_srvs::srv::SetBool::Request::SharedPtr request,
        std_srvs::srv::SetBool::Response::SharedPtr response) {
        if (!request->data) {
          DisableAutonomy();
          response->success = true;
          response->message = "autonomy disabled";
          return;
        }
        if (!robot_safe_) {
          response->success = false;
          response->message = "robot_safe is false";
          return;
        }
        if (handle_active_) {
          response->success = false;
          response->message = "handle is active";
          return;
        }
        if (core_.EmergencyStopLatched()) {
          response->success = false;
          response->message = "emergency stop is latched";
          return;
        }
        enabled_ = true;
        manual_takeover_latched_ = false;
        core_.SetEnabled(true);
        response->success = true;
        response->message = "autonomy enabled";
      });
    reset_service_ = create_service<std_srvs::srv::Trigger>(
      "/robottrack/reset_emergency_stop",
      [this](const std_srvs::srv::Trigger::Request::SharedPtr,
        std_srvs::srv::Trigger::Response::SharedPtr response) {
        response->success = core_.ResetEmergencyStop();
        enabled_ = false;
        response->message = response->success ?
          "emergency stop reset; autonomy remains disabled" :
          "reset rejected because robot_safe is false";
      });

    const auto period = std::chrono::duration<double>(1.0 / publish_rate_hz_);
    timer_ = create_wall_timer(
      std::chrono::duration_cast<std::chrono::nanoseconds>(period),
      std::bind(&CommandSupervisorNode::PublishDecision, this));

    RCLCPP_INFO(
      get_logger(),
      "Supervisor starts disabled and unsafe; /robottrack/enable requires robot_safe and a neutral handle");
  }

private:
  SupervisorConfig LoadConfig()
  {
    SupervisorConfig config;
    config.max_linear_x = declare_parameter<double>("max_linear_x", 0.10);
    config.max_linear_y = declare_parameter<double>("max_linear_y", 0.0);
    config.max_angular_z = declare_parameter<double>("max_angular_z", 0.20);
    config.command_timeout = declare_parameter<double>("command_timeout", 0.20);
    return config;
  }

  void DisableAutonomy()
  {
    enabled_ = false;
    core_.SetEnabled(false);
  }

  void PublishDecision()
  {
    const auto decision = core_.Evaluate(SteadyNowSeconds());
    geometry_msgs::msg::Twist output;
    output.linear.x = decision.command.linear_x;
    output.linear.y = decision.command.linear_y;
    output.angular.z = decision.command.angular_z;
    command_publisher_->publish(output);

    diagnostic_msgs::msg::DiagnosticArray array;
    array.header.stamp = now();
    diagnostic_msgs::msg::DiagnosticStatus status;
    status.name = "robottrack/command_supervisor";
    status.hardware_id = "lite3";
    status.level = decision.reason == StopReason::kNone ?
      diagnostic_msgs::msg::DiagnosticStatus::OK :
      diagnostic_msgs::msg::DiagnosticStatus::WARN;
    status.message = ToString(decision.reason);
    status.values.push_back(KeyValue("state", ToString(decision.state)));
    status.values.push_back(KeyValue("enabled", enabled_ ? "true" : "false"));
    status.values.push_back(KeyValue("robot_safe", robot_safe_ ? "true" : "false"));
    status.values.push_back(KeyValue("handle_active", handle_active_ ? "true" : "false"));
    status.values.push_back(KeyValue(
      "manual_takeover_latched", manual_takeover_latched_ ? "true" : "false"));
    status.values.push_back(KeyValue(
      "emergency_stop_latched", core_.EmergencyStopLatched() ? "true" : "false"));
    array.status.push_back(status);
    status_publisher_->publish(array);
  }

  double handle_deadband_{0.05};
  double publish_rate_hz_{20.0};
  SupervisorCore core_;
  bool enabled_{false};
  bool robot_safe_{false};
  bool handle_active_{false};
  bool manual_takeover_latched_{false};

  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr command_publisher_;
  rclcpp::Publisher<diagnostic_msgs::msg::DiagnosticArray>::SharedPtr status_publisher_;
  rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr auto_subscription_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr robot_safe_subscription_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr emergency_stop_subscription_;
  rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr handle_subscription_;
  rclcpp::Service<std_srvs::srv::SetBool>::SharedPtr enable_service_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr reset_service_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace command_supervisor

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<command_supervisor::CommandSupervisorNode>());
  rclcpp::shutdown();
  return 0;
}
