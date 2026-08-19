#include "robottrack_runtime/engine_factory.hpp"
#include "robottrack_runtime/image_adapter.hpp"
#include "robottrack_runtime/runtime_core.hpp"
#include "robottrack_runtime/runtime_mailbox.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "diagnostic_msgs/msg/diagnostic_status.hpp"
#include "diagnostic_msgs/msg/key_value.hpp"
#include "rclcpp/rclcpp.hpp"
#include "robottrack_interfaces/msg/instruction.hpp"
#include "robottrack_interfaces/msg/trajectory.hpp"
#include "sensor_msgs/msg/image.hpp"

namespace robottrack_runtime
{
namespace
{

diagnostic_msgs::msg::KeyValue KeyValue(const std::string & key, const std::string & value)
{
  diagnostic_msgs::msg::KeyValue result;
  result.key = key;
  result.value = value;
  return result;
}

std::string BoolString(bool value)
{
  return value ? "true" : "false";
}

}  // namespace

class RobotTrackRuntimeNode final : public rclcpp::Node
{
public:
  RobotTrackRuntimeNode()
  : Node("robottrack_runtime")
  {
    const auto image_topic = declare_parameter<std::string>(
      "image_topic", "/rkros/vcam/image_raw");
    const auto instruction_topic = declare_parameter<std::string>(
      "instruction_topic", "/robottrack/instruction");
    const auto trajectory_topic = declare_parameter<std::string>(
      "trajectory_topic", "/robottrack/trajectory");
    const auto status_topic = declare_parameter<std::string>(
      "status_topic", "/robottrack/runtime_status");

    EngineFactoryConfig engine_config;
    engine_config.backend = declare_parameter<std::string>("engine_backend", "rknn");
    engine_config.rknn.model_dir = declare_parameter<std::string>("model_dir", "");
    engine_config.rknn.policy_dir = declare_parameter<std::string>("policy_dir", "");
    engine_config.rknn.dino_core_mask = CoreMaskParameter("dino_core_mask", 255);
    engine_config.rknn.siglip_core_mask = CoreMaskParameter("siglip_core_mask", 255);
    engine_config.rknn.policy_core_mask = CoreMaskParameter("policy_core_mask", 255);
    engine_config.mock.fault_mode = ParseMockFaultMode(
      declare_parameter<std::string>("mock_fault_mode", "none"));
    const auto mock_delay_ms = declare_parameter<int>("mock_delay_ms", 0);
    if (mock_delay_ms < 0) {
      throw std::invalid_argument("mock_delay_ms must be non-negative");
    }
    engine_config.mock.delay_ms = static_cast<std::uint32_t>(mock_delay_ms);
    engine_config.mock.point_spacing_m = declare_parameter<double>("mock_point_spacing_m", 0.2);

    RuntimeConfig runtime_config;
    runtime_config.max_image_age_sec = declare_parameter<double>("max_image_age_sec", 1.0);
    runtime_config.future_tolerance_sec = declare_parameter<double>("future_tolerance_sec", 0.05);
    runtime_config.trajectory_dt_sec = declare_parameter<double>("trajectory_dt_sec", 0.1);
    runtime_config.point0_tolerance = declare_parameter<double>("point0_tolerance", 1.0e-6);
    const double status_rate_hz = declare_parameter<double>("status_rate_hz", 5.0);
    if (!std::isfinite(status_rate_hz) || status_rate_hz <= 0.0) {
      throw std::invalid_argument("status_rate_hz must be finite and positive");
    }

    core_ = std::make_unique<RuntimeCore>(CreateEngine(engine_config), runtime_config);
    backend_name_ = core_->EngineName();
    trajectory_publisher_ = create_publisher<robottrack_interfaces::msg::Trajectory>(
      trajectory_topic, rclcpp::QoS(10));
    status_publisher_ = create_publisher<diagnostic_msgs::msg::DiagnosticArray>(
      status_topic, rclcpp::QoS(10));

    instruction_subscription_ = create_subscription<robottrack_interfaces::msg::Instruction>(
      instruction_topic, rclcpp::QoS(10),
      [this](robottrack_interfaces::msg::Instruction::ConstSharedPtr message) {
        mailbox_.SubmitInstruction(InstructionCommand{message->version, message->text});
      });
    const auto image_qos = rclcpp::QoS(rclcpp::KeepLast(1)).best_effort().durability_volatile();
    image_subscription_ = create_subscription<sensor_msgs::msg::Image>(
      image_topic, image_qos,
      [this](sensor_msgs::msg::Image::ConstSharedPtr message) {
        OnImage(*message);
      });

    const auto status_period = std::chrono::duration<double>(1.0 / status_rate_hz);
    status_timer_ = create_wall_timer(
      std::chrono::duration_cast<std::chrono::nanoseconds>(status_period),
      [this]() {PublishStatus();});
    worker_ = std::thread([this]() {WorkerLoop();});

    RCLCPP_INFO(
      get_logger(), "runtime started: backend=%s image=%s instruction=%s trajectory=%s",
      backend_name_.c_str(), image_topic.c_str(), instruction_topic.c_str(),
      trajectory_topic.c_str());
  }

  ~RobotTrackRuntimeNode() override
  {
    mailbox_.Stop();
    if (worker_.joinable()) {
      worker_.join();
    }
  }

private:
  std::uint32_t CoreMaskParameter(const std::string & name, std::int64_t default_value)
  {
    const auto value = declare_parameter<std::int64_t>(name, default_value);
    if (value <= 0 ||
      static_cast<std::uint64_t>(value) > std::numeric_limits<std::uint32_t>::max())
    {
      throw std::invalid_argument(name + " must be in uint32 range and non-zero");
    }
    return static_cast<std::uint32_t>(value);
  }

  struct StatusSnapshot
  {
    RuntimeStats stats{};
    std::string last_error{"waiting for a valid instruction and image"};
    std::string last_reject_reason{"missing_instruction"};
    std::uint64_t instruction_version{0};
    std::uint64_t conversion_failures{0};
    bool ready{false};
  };

  void OnImage(const sensor_msgs::msg::Image & message)
  {
    ImageBufferView view;
    view.width = message.width;
    view.height = message.height;
    view.step = message.step;
    view.encoding = message.encoding;
    view.data = message.data.empty() ? nullptr : message.data.data();
    view.size = message.data.size();
    view.stamp_sec = rclcpp::Time(message.header.stamp).seconds();
    RgbFrame frame;
    const auto result = ConvertImageToRgb(view, &frame);
    if (result != ImageConversionResult::kSuccess) {
      std::lock_guard<std::mutex> lock(status_mutex_);
      ++status_.conversion_failures;
      status_.ready = false;
      status_.last_reject_reason = "image_conversion";
      status_.last_error = std::string("image rejected: ") + ToString(result);
      return;
    }
    mailbox_.SubmitFrame(std::move(frame));
  }

  void WorkerLoop()
  {
    std::optional<InstructionCommand> instruction;
    std::optional<RgbFrame> frame;
    while (mailbox_.WaitTake(&instruction, &frame)) {
      if (instruction.has_value()) {
        const auto result = core_->SetInstruction(instruction->version, instruction->text);
        instruction_blocked_ = result != InstructionUpdateResult::kAccepted &&
          result != InstructionUpdateResult::kCacheHit;
        if (instruction_blocked_) {
          UpdateStatus(false, ToString(result), core_->LastError());
        } else if (result == InstructionUpdateResult::kAccepted) {
          UpdateStatus(false, "awaiting_frame", "waiting for a frame for the new instruction");
        } else {
          RefreshCounters();
        }
      }
      if (frame.has_value()) {
        if (instruction_blocked_) {
          UpdateStatus(false, "instruction_blocked", core_->LastError());
        } else {
          RuntimeTrajectory trajectory;
          const auto result = core_->ProcessFrame(*frame, this->now().seconds(), &trajectory);
          if (result == ProcessResult::kSuccess) {
            PublishTrajectory(trajectory);
            UpdateStatus(true, "none", std::string());
          } else {
            UpdateStatus(false, ToString(core_->LastRejectReason()), core_->LastError());
          }
        }
      }
      instruction.reset();
      frame.reset();
    }
  }

  void UpdateStatus(bool ready, const std::string & reason, const std::string & error)
  {
    std::lock_guard<std::mutex> lock(status_mutex_);
    status_.stats = core_->Stats();
    status_.instruction_version = core_->InstructionVersion();
    status_.ready = ready;
    status_.last_reject_reason = reason;
    status_.last_error = error;
  }

  void RefreshCounters()
  {
    std::lock_guard<std::mutex> lock(status_mutex_);
    status_.stats = core_->Stats();
    status_.instruction_version = core_->InstructionVersion();
  }

  void PublishTrajectory(const RuntimeTrajectory & trajectory)
  {
    robottrack_interfaces::msg::Trajectory message;
    const auto stamp_nanoseconds = static_cast<std::int64_t>(
      std::llround(trajectory.image_stamp_sec * 1.0e9));
    message.header.stamp = rclcpp::Time(stamp_nanoseconds);
    message.header.frame_id = "base_link";
    message.result_stamp = this->now();
    message.dt = trajectory.dt_sec;
    message.inference_sec = trajectory.inference_sec;
    message.sequence_id = trajectory.sequence_id;
    message.instruction_version = trajectory.instruction_version;
    for (std::size_t i = 0; i < trajectory.points.size(); ++i) {
      message.points[i].x = trajectory.points[i].x;
      message.points[i].y = trajectory.points[i].y;
      message.points[i].yaw = trajectory.points[i].yaw;
    }
    trajectory_publisher_->publish(message);
  }

  void PublishStatus()
  {
    StatusSnapshot snapshot;
    {
      std::lock_guard<std::mutex> lock(status_mutex_);
      snapshot = status_;
    }
    diagnostic_msgs::msg::DiagnosticArray array;
    array.header.stamp = this->now();
    diagnostic_msgs::msg::DiagnosticStatus item;
    item.name = "robottrack_runtime";
    item.hardware_id = backend_name_;
    item.level = snapshot.ready ? diagnostic_msgs::msg::DiagnosticStatus::OK :
      diagnostic_msgs::msg::DiagnosticStatus::ERROR;
    item.message = snapshot.ready ? "runtime ready" : snapshot.last_error;
    item.values = {
      KeyValue("backend", backend_name_),
      KeyValue("ready", BoolString(snapshot.ready)),
      KeyValue("last_reject_reason", snapshot.last_reject_reason),
      KeyValue("last_error", snapshot.last_error),
      KeyValue("instruction_version", std::to_string(snapshot.instruction_version)),
      KeyValue("successful_inferences", std::to_string(snapshot.stats.successful_inferences)),
      KeyValue("engine_failures", std::to_string(snapshot.stats.engine_failures)),
      KeyValue("rejected_frames", std::to_string(snapshot.stats.rejected_frames)),
      KeyValue("conversion_failures", std::to_string(snapshot.conversion_failures)),
      KeyValue("replaced_frames", std::to_string(mailbox_.ReplacedFrames())),
    };
    array.status.push_back(std::move(item));
    status_publisher_->publish(array);
  }

  std::unique_ptr<RuntimeCore> core_;
  RuntimeMailbox mailbox_;
  std::thread worker_;
  std::string backend_name_;
  bool instruction_blocked_{true};

  std::mutex status_mutex_;
  StatusSnapshot status_{};

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_subscription_;
  rclcpp::Subscription<robottrack_interfaces::msg::Instruction>::SharedPtr
    instruction_subscription_;
  rclcpp::Publisher<robottrack_interfaces::msg::Trajectory>::SharedPtr trajectory_publisher_;
  rclcpp::Publisher<diagnostic_msgs::msg::DiagnosticArray>::SharedPtr status_publisher_;
  rclcpp::TimerBase::SharedPtr status_timer_;
};

}  // namespace robottrack_runtime

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<robottrack_runtime::RobotTrackRuntimeNode>());
  rclcpp::shutdown();
  return 0;
}
