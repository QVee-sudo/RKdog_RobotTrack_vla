"""Normalize Gazebo P3D ground truth into the Lite3 /leg_odom2 contract."""

from typing import Optional

import rclpy
from nav_msgs.msg import Odometry
from rclpy.node import Node
from rclpy.qos import QoSProfile, ReliabilityPolicy
from std_srvs.srv import Trigger

from robottrack_sim.odom_math import (
    QuaternionTuple,
    Vector3Tuple,
    all_finite,
    normalize_quaternion,
    relative_pose,
    relative_vector,
)


class OdomReframer(Node):
    def __init__(self) -> None:
        super().__init__("odom_reframer")
        input_topic = self.declare_parameter(
            "input_topic", "/robottrack_sim/ground_truth"
        ).value
        output_topic = self.declare_parameter("output_topic", "/leg_odom2").value
        self._odom_frame = self.declare_parameter("odom_frame", "odom").value
        self._base_frame = self.declare_parameter("base_frame", "base_link").value
        self._zero_on_first_message = self.declare_parameter(
            "zero_on_first_message", True
        ).value

        self._origin_position: Optional[Vector3Tuple] = None
        self._origin_orientation: Optional[QuaternionTuple] = None
        if not self._zero_on_first_message:
            self._origin_position = (0.0, 0.0, 0.0)
            self._origin_orientation = (0.0, 0.0, 0.0, 1.0)

        qos = QoSProfile(depth=20, reliability=ReliabilityPolicy.RELIABLE)
        self._publisher = self.create_publisher(Odometry, output_topic, qos)
        self._subscription = self.create_subscription(
            Odometry, input_topic, self._on_odom, qos
        )
        self._reset_service = self.create_service(
            Trigger, "/robottrack_sim/reset_odom", self._on_reset
        )
        self.get_logger().info(
            f"reframing {input_topic} -> {output_topic} "
            f"({self._odom_frame} -> {self._base_frame})"
        )

    def _on_reset(self, _request: Trigger.Request, response: Trigger.Response):
        self._origin_position = None
        self._origin_orientation = None
        response.success = True
        response.message = "odometry origin will reset on the next valid sample"
        return response

    def _on_odom(self, message: Odometry) -> None:
        position = (
            message.pose.pose.position.x,
            message.pose.pose.position.y,
            message.pose.pose.position.z,
        )
        orientation = (
            message.pose.pose.orientation.x,
            message.pose.pose.orientation.y,
            message.pose.pose.orientation.z,
            message.pose.pose.orientation.w,
        )
        linear = (
            message.twist.twist.linear.x,
            message.twist.twist.linear.y,
            message.twist.twist.linear.z,
        )
        angular = (
            message.twist.twist.angular.x,
            message.twist.twist.angular.y,
            message.twist.twist.angular.z,
        )
        if not all_finite(position + orientation + linear + angular):
            self.get_logger().warning("dropping non-finite Gazebo odometry")
            return
        try:
            orientation = normalize_quaternion(orientation)
            if self._origin_position is None or self._origin_orientation is None:
                self._origin_position = position
                self._origin_orientation = orientation
            local_position, local_orientation = relative_pose(
                self._origin_position,
                self._origin_orientation,
                position,
                orientation,
            )
            local_linear = relative_vector(self._origin_orientation, linear)
            local_angular = relative_vector(self._origin_orientation, angular)
        except ValueError as error:
            self.get_logger().warning(f"dropping invalid Gazebo odometry: {error}")
            return

        output = Odometry()
        output.header.stamp = message.header.stamp
        output.header.frame_id = self._odom_frame
        output.child_frame_id = self._base_frame
        output.pose.pose.position.x = local_position[0]
        output.pose.pose.position.y = local_position[1]
        output.pose.pose.position.z = local_position[2]
        output.pose.pose.orientation.x = local_orientation[0]
        output.pose.pose.orientation.y = local_orientation[1]
        output.pose.pose.orientation.z = local_orientation[2]
        output.pose.pose.orientation.w = local_orientation[3]
        output.pose.covariance = message.pose.covariance
        output.twist.twist.linear.x = local_linear[0]
        output.twist.twist.linear.y = local_linear[1]
        output.twist.twist.linear.z = local_linear[2]
        output.twist.twist.angular.x = local_angular[0]
        output.twist.twist.angular.y = local_angular[1]
        output.twist.twist.angular.z = local_angular[2]
        output.twist.covariance = message.twist.covariance
        self._publisher.publish(output)


def main(args=None) -> None:
    rclpy.init(args=args)
    node = OdomReframer()
    try:
        rclpy.spin(node)
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
