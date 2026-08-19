#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <limits>
#include <stdexcept>
#include <vector>

#include "rclcpp/rclcpp.hpp"

#include "builtin_interfaces/msg/time.hpp"
#include "geometry_msgs/msg/pose_stamped.hpp"
#include "geometry_msgs/msg/quaternion.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "nav_msgs/msg/odometry.hpp"
#include "nav_msgs/msg/path.hpp"
#include "robottrack_interfaces/msg/trajectory.hpp"
#include "trajectory_controller/controller_safety.hpp"
#include "trajectory_controller/polyline_lookahead.hpp"

namespace
{

constexpr double kPi = 3.14159265358979323846;

double QuaternionToYaw(const geometry_msgs::msg::Quaternion & q)
{
  const double norm_squared = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
  if (!std::isfinite(norm_squared) || norm_squared <= 1e-12) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  const double siny_cosp = 2.0 * (q.w * q.z + q.x * q.y);
  const double cosy_cosp = 1.0 - 2.0 * (q.y * q.y + q.z * q.z);
  return std::atan2(siny_cosp, cosy_cosp);
}

}  // namespace

class PathFollowerNode : public rclcpp::Node
{
public:
  PathFollowerNode()
  : Node("path_follower_node")
  {
    // Topics.
    odom_topic_ = declare_parameter<std::string>("odom_topic", "/leg_odom2");
    trajectory_topic_ = declare_parameter<std::string>("trajectory_topic", "/robottrack/trajectory");
    cmd_vel_raw_topic_ = declare_parameter<std::string>("cmd_vel_raw_topic", "/robottrack/cmd_vel_raw");
    debug_path_topic_ = declare_parameter<std::string>("debug_path_topic", "/robottrack/debug_path");

    // Controller parameters.
    control_rate_ = declare_parameter<double>("control_rate", 20.0);
    lookahead_min_dis_ = declare_parameter<double>("lookahead_min_dis", 0.10);
    lookahead_max_dis_ = declare_parameter<double>("lookahead_max_dis", 0.20);
    lookahead_time_gain_ = declare_parameter<double>("lookahead_time_gain", 0.50);
    yaw_rate_gain_ = declare_parameter<double>("yaw_rate_gain", 7.5);
    stop_yaw_rate_gain_ = declare_parameter<double>("stop_yaw_rate_gain", 7.5);
    max_yaw_rate_deg_ = declare_parameter<double>("max_yaw_rate_deg", 11.4591559);
    max_speed_ = declare_parameter<double>("max_speed", 0.10);
    max_accel_ = declare_parameter<double>("max_accel", 1.0);
    dir_diff_thre_ = declare_parameter<double>("dir_diff_thre", 0.1);
    stop_dis_thre_ = declare_parameter<double>("stop_dis_thre", 0.2);
    slow_down_dis_thre_ = declare_parameter<double>("slow_down_dis_thre", 0.85);
    no_rot_at_goal_ = declare_parameter<bool>("no_rot_at_goal", true);
    two_way_drive_ = declare_parameter<bool>("two_way_drive", false);
    switch_time_thre_ = declare_parameter<double>("switch_time_thre", 1.0);
    trajectory_timeout_ = declare_parameter<double>("trajectory_timeout", 0.50);
    ema_alpha_ = declare_parameter<double>("ema_alpha", 0.3);
    odom_buffer_size_ = declare_parameter<int>("odom_buffer_size", 200);
    odom_buffer_duration_ = declare_parameter<double>("odom_buffer_duration", 3.0);
    odom_timeout_ = declare_parameter<double>("odom_timeout", 0.20);
    publish_debug_path_ = declare_parameter<bool>("publish_debug_path", true);

    if (odom_buffer_size_ < 2 || odom_buffer_duration_ <= 0.0 || odom_timeout_ < 0.0 ||
      trajectory_timeout_ <= 0.0 || lookahead_min_dis_ <= 0.0 ||
      lookahead_max_dis_ < lookahead_min_dis_ || lookahead_time_gain_ < 0.0)
    {
      throw std::invalid_argument("invalid trajectory controller safety timeout/buffer parameters");
    }
    odom_buffer_ = std::make_unique<trajectory_controller::OdomBuffer>(
      static_cast<std::size_t>(odom_buffer_size_), odom_buffer_duration_);
    trajectory_validation_config_.max_result_age_sec = trajectory_timeout_;
    max_yaw_rate_ = max_yaw_rate_deg_ * kPi / 180.0;

    rclcpp::QoS qos(10);
    odom_sub_ = create_subscription<nav_msgs::msg::Odometry>(
      odom_topic_, qos,
      [this](nav_msgs::msg::Odometry::ConstSharedPtr msg) {
        OnOdom(*msg);
      });

    trajectory_sub_ = create_subscription<robottrack_interfaces::msg::Trajectory>(
      trajectory_topic_, qos,
      [this](robottrack_interfaces::msg::Trajectory::ConstSharedPtr msg) {
        OnTrajectory(*msg);
      });

    cmd_vel_raw_pub_ = create_publisher<geometry_msgs::msg::Twist>(cmd_vel_raw_topic_, qos);
    debug_path_pub_ = create_publisher<nav_msgs::msg::Path>(debug_path_topic_, qos);

    const auto period = std::chrono::duration<double>(1.0 / std::max(control_rate_, 1.0));
    control_timer_ = create_wall_timer(
      period, [this]() {
        OnControlTimer();
      });

    RCLCPP_INFO(
      get_logger(),
      "path_follower_node started: odom=%s, trajectory=%s, cmd_vel_raw=%s",
      odom_topic_.c_str(), trajectory_topic_.c_str(), cmd_vel_raw_topic_.c_str());
  }

private:
  void OnOdom(const nav_msgs::msg::Odometry & msg)
  {
    trajectory_controller::OdomSample sample;
    sample.stamp_sec = rclcpp::Time(msg.header.stamp).seconds();
    sample.x = msg.pose.pose.position.x;
    sample.y = msg.pose.pose.position.y;
    sample.yaw = QuaternionToYaw(msg.pose.pose.orientation);

    const auto result = odom_buffer_->Add(sample);
    if (result != trajectory_controller::OdomAddResult::kAccepted) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000, "Rejected odom: %s",
        trajectory_controller::ToString(result));
    }
  }

  void OnTrajectory(const robottrack_interfaces::msg::Trajectory & msg)
  {
    const rclcpp::Time image_stamp(msg.header.stamp);
    const rclcpp::Time result_stamp(msg.result_stamp);
    trajectory_controller::TrajectoryInput input;
    input.frame_id = msg.header.frame_id;
    input.image_stamp_sec = image_stamp.seconds();
    input.result_stamp_sec = result_stamp.seconds();
    input.dt = msg.dt;
    input.sequence_id = msg.sequence_id;
    input.instruction_version = msg.instruction_version;
    for (std::size_t i = 0U; i < input.points.size(); ++i) {
      input.points[i].x = msg.points[i].x;
      input.points[i].y = msg.points[i].y;
      input.points[i].yaw = msg.points[i].yaw;
    }

    auto reject_reason = trajectory_controller::ValidateTrajectory(
      input, this->now().seconds(), trajectory_validation_config_);
    if (reject_reason == trajectory_controller::TrajectoryRejectReason::kNone) {
      reject_reason = trajectory_order_tracker_.Check(input);
    }
    if (reject_reason != trajectory_controller::TrajectoryRejectReason::kNone) {
      path_init_ = false;
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000, "Rejected trajectory: %s",
        trajectory_controller::ToString(reject_reason));
      return;
    }

    trajectory_controller::OdomSample ref;
    if (!odom_buffer_->SampleAt(input.image_stamp_sec, ref)) {
      path_init_ = false;
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Rejected trajectory: image stamp is outside the odom interpolation window.");
      return;
    }

    trajectory_controller::OdomSample current;
    if (!odom_buffer_->Latest(current)) {
      path_init_ = false;
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Rejected trajectory: current odom is unavailable.");
      return;
    }

    const double initial_dx = current.x - ref.x;
    const double initial_dy = current.y - ref.y;
    const double cos_ref = std::cos(ref.yaw);
    const double sin_ref = std::sin(ref.yaw);
    const trajectory_controller::PlanarPoint initial_robot{
      cos_ref * initial_dx + sin_ref * initial_dy,
      -sin_ref * initial_dx + cos_ref * initial_dy};
    std::vector<trajectory_controller::PlanarPoint> tracking_path;
    tracking_path.reserve(msg.points.size());
    for (const auto & point : msg.points) {
      tracking_path.push_back({point.x, point.y});
    }
    if (!lookahead_tracker_.SetPath(tracking_path, initial_robot)) {
      path_init_ = false;
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Rejected trajectory: continuous polyline initialization failed.");
      return;
    }

    path_x_.clear();
    path_y_.clear();
    path_yaw_.clear();
    for (const auto & point : msg.points) {
      path_x_.push_back(point.x);
      path_y_.push_back(point.y);
      path_yaw_.push_back(point.yaw);
    }

    ref_x_ = ref.x;
    ref_y_ = ref.y;
    ref_yaw_ = ref.yaw;
    ref_stamp_ = image_stamp;
    result_stamp_ = result_stamp;
    vehicle_speed_ = 0.0;
    path_init_ = true;
    trajectory_order_tracker_.Accept(input);

    if (publish_debug_path_) {
      PublishDebugPath();
    }
  }

  void OnControlTimer()
  {
    if (!path_init_ || odom_buffer_->Empty()) {
      PublishStop();
      return;
    }

    const rclcpp::Time now = this->now();
    const double trajectory_age = (now - result_stamp_).seconds();
    if (trajectory_age < 0.0 || trajectory_age > trajectory_timeout_) {
      path_init_ = false;
      PublishStop();
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Trajectory timeout, stopping.");
      return;
    }

    trajectory_controller::OdomSample current;
    if (!odom_buffer_->IsFresh(now.seconds(), odom_timeout_) || !odom_buffer_->Latest(current)) {
      PublishStop();
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Odom missing, stale or future-dated, stopping.");
      return;
    }
    const double dx = current.x - ref_x_;
    const double dy = current.y - ref_y_;
    const double cos_ref = std::cos(ref_yaw_);
    const double sin_ref = std::sin(ref_yaw_);
    const double rel_x = cos_ref * dx + sin_ref * dy;
    const double rel_y = -sin_ref * dx + cos_ref * dy;
    const double rel_yaw = trajectory_controller::NormalizeAngle(current.yaw - ref_yaw_);

    const int path_size = static_cast<int>(path_x_.size());
    if (path_size <= 1) {
      PublishStop();
      return;
    }

    double lookahead_dis = 0.0;
    if (!trajectory_controller::ComputeAdaptiveLookahead(
        last_vx_, lookahead_min_dis_, lookahead_max_dis_, lookahead_time_gain_,
        &lookahead_dis))
    {
      path_init_ = false;
      PublishStop();
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Invalid adaptive lookahead configuration, stopping.");
      return;
    }
    trajectory_controller::PolylineLookaheadResult lookahead_result;
    if (!lookahead_tracker_.Compute(
        {rel_x, rel_y}, lookahead_dis, &lookahead_result))
    {
      path_init_ = false;
      PublishStop();
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Continuous lookahead projection failed, stopping.");
      return;
    }

    const double target_dx = lookahead_result.target.x - rel_x;
    const double target_dy = lookahead_result.target.y - rel_y;
    const double remaining_path = std::max(
      0.0, lookahead_result.total_length_m - lookahead_result.progress_m);
    const double path_dir = std::atan2(target_dy, target_dx);
    double dir_diff = trajectory_controller::NormalizeAngle(rel_yaw - path_dir);

    if (two_way_drive_) {
      const double now_sec = now.seconds();
      if (std::fabs(dir_diff) > kPi / 2.0 && nav_fwd_ &&
        now_sec - last_switch_time_ > switch_time_thre_) {
        nav_fwd_ = false;
        last_switch_time_ = now_sec;
      } else if (std::fabs(dir_diff) < kPi / 2.0 && !nav_fwd_ &&
        now_sec - last_switch_time_ > switch_time_thre_) {
        nav_fwd_ = true;
        last_switch_time_ = now_sec;
      }
    }

    double target_speed = max_speed_;
    if (!nav_fwd_) {
      dir_diff = trajectory_controller::NormalizeAngle(dir_diff + kPi);
      target_speed *= -1.0;
    }

    const double speed_switch_thre = 2.0 * max_accel_ / std::max(control_rate_, 1.0);
    const double gain =
      std::fabs(vehicle_speed_) < speed_switch_thre ? stop_yaw_rate_gain_ : yaw_rate_gain_;
    double yaw_rate = -gain * dir_diff;

    if (yaw_rate > max_yaw_rate_) {
      yaw_rate = max_yaw_rate_;
    } else if (yaw_rate < -max_yaw_rate_) {
      yaw_rate = -max_yaw_rate_;
    }

    if (remaining_path < stop_dis_thre_ && no_rot_at_goal_) {
      yaw_rate = 0.0;
    }

    if (remaining_path < slow_down_dis_thre_ && slow_down_dis_thre_ > 1e-9) {
      target_speed *= remaining_path / slow_down_dis_thre_;
    }

    const double accel_step = max_accel_ / std::max(control_rate_, 1.0);
    if (std::fabs(dir_diff) < dir_diff_thre_ && remaining_path > stop_dis_thre_) {
      if (vehicle_speed_ < target_speed) {
        vehicle_speed_ = std::min(target_speed, vehicle_speed_ + accel_step);
      } else if (vehicle_speed_ > target_speed) {
        vehicle_speed_ = std::max(target_speed, vehicle_speed_ - accel_step);
      }
    } else {
      if (vehicle_speed_ > 0.0) {
        vehicle_speed_ = std::max(0.0, vehicle_speed_ - accel_step);
      } else if (vehicle_speed_ < 0.0) {
        vehicle_speed_ = std::min(0.0, vehicle_speed_ + accel_step);
      }
    }

    const double alpha = std::clamp(ema_alpha_, 0.0, 1.0);
    last_vx_ = alpha * vehicle_speed_ + (1.0 - alpha) * last_vx_;
    last_wz_ = alpha * yaw_rate + (1.0 - alpha) * last_wz_;

    geometry_msgs::msg::Twist cmd;
    cmd.linear.x = std::fabs(last_vx_) < 1e-3 ? 0.0 : last_vx_;
    cmd.linear.y = 0.0;
    cmd.angular.z = std::fabs(last_wz_) < 1e-4 ? 0.0 : last_wz_;
    cmd_vel_raw_pub_->publish(cmd);
  }

  void PublishStop()
  {
    geometry_msgs::msg::Twist cmd;
    cmd.linear.x = 0.0;
    cmd.linear.y = 0.0;
    cmd.angular.z = 0.0;
    cmd_vel_raw_pub_->publish(cmd);
    last_vx_ = 0.0;
    last_wz_ = 0.0;
  }

  void PublishDebugPath()
  {
    nav_msgs::msg::Path path;
    path.header.stamp = ref_stamp_;
    path.header.frame_id = "base_link";

    for (size_t i = 0; i < path_x_.size(); ++i) {
      geometry_msgs::msg::PoseStamped pose;
      pose.header = path.header;
      pose.pose.position.x = path_x_[i];
      pose.pose.position.y = path_y_[i];
      pose.pose.position.z = 0.0;
      pose.pose.orientation.w = 1.0;
      path.poses.push_back(pose);
    }
    debug_path_pub_->publish(path);
  }

  std::string odom_topic_;
  std::string trajectory_topic_;
  std::string cmd_vel_raw_topic_;
  std::string debug_path_topic_;

  double control_rate_{20.0};
  double lookahead_min_dis_{0.10};
  double lookahead_max_dis_{0.20};
  double lookahead_time_gain_{0.50};
  double yaw_rate_gain_{7.5};
  double stop_yaw_rate_gain_{7.5};
  double max_yaw_rate_deg_{11.4591559};
  double max_yaw_rate_{0.0};
  double max_speed_{0.10};
  double max_accel_{1.0};
  double dir_diff_thre_{0.1};
  double stop_dis_thre_{0.2};
  double slow_down_dis_thre_{0.85};
  bool no_rot_at_goal_{true};
  bool two_way_drive_{false};
  double switch_time_thre_{1.0};
  double trajectory_timeout_{0.50};
  double ema_alpha_{0.3};
  int odom_buffer_size_{200};
  double odom_buffer_duration_{3.0};
  double odom_timeout_{0.20};
  bool publish_debug_path_{true};

  std::unique_ptr<trajectory_controller::OdomBuffer> odom_buffer_;
  trajectory_controller::TrajectoryValidationConfig trajectory_validation_config_;
  trajectory_controller::TrajectoryOrderTracker trajectory_order_tracker_;
  trajectory_controller::PolylineLookaheadTracker lookahead_tracker_;

  rclcpp::Subscription<nav_msgs::msg::Odometry>::SharedPtr odom_sub_;
  rclcpp::Subscription<robottrack_interfaces::msg::Trajectory>::SharedPtr trajectory_sub_;
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_raw_pub_;
  rclcpp::Publisher<nav_msgs::msg::Path>::SharedPtr debug_path_pub_;
  rclcpp::TimerBase::SharedPtr control_timer_;

  bool path_init_{false};
  std::vector<double> path_x_;
  std::vector<double> path_y_;
  std::vector<double> path_yaw_;
  rclcpp::Time ref_stamp_;
  rclcpp::Time result_stamp_;
  double ref_x_{0.0};
  double ref_y_{0.0};
  double ref_yaw_{0.0};
  double vehicle_speed_{0.0};
  double last_vx_{0.0};
  double last_wz_{0.0};
  bool nav_fwd_{true};
  double last_switch_time_{0.0};
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<PathFollowerNode>());
  rclcpp::shutdown();
  return 0;
}
