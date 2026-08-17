import time
import unittest

from ament_index_python.packages import get_package_share_directory
import launch
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
import launch_testing
import pytest
import rclpy
from geometry_msgs.msg import Twist
from nav_msgs.msg import Odometry
from rclpy.qos import DurabilityPolicy, QoSProfile, ReliabilityPolicy
from robottrack_interfaces.msg import Trajectory
from std_msgs.msg import Bool
from std_srvs.srv import SetBool


@pytest.mark.launch_test
def generate_test_description():
    launch_file = (
        get_package_share_directory("robottrack_bringup")
        + "/launch/safe_control.launch.py"
    )
    return launch.LaunchDescription(
        [
            IncludeLaunchDescription(PythonLaunchDescriptionSource(launch_file)),
            launch_testing.actions.ReadyToTest(),
        ]
    )


class TestSafeControlLoop(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        rclpy.init()
        cls.node = rclpy.create_node("safe_control_loop_test")
        cls.odom_publisher = cls.node.create_publisher(Odometry, "/leg_odom2", 10)
        cls.trajectory_publisher = cls.node.create_publisher(
            Trajectory, "/robottrack/trajectory", 10
        )
        cls.safe_publisher = cls.node.create_publisher(
            Bool, "/robottrack/robot_safe", 10
        )
        motion_qos = QoSProfile(
            depth=1,
            reliability=ReliabilityPolicy.BEST_EFFORT,
            durability=DurabilityPolicy.VOLATILE,
        )
        cls.outputs = []
        cls.output_subscription = cls.node.create_subscription(
            Twist, "/cmd_vel", lambda message: cls.outputs.append(message), motion_qos
        )
        cls.enable_client = cls.node.create_client(SetBool, "/robottrack/enable")
        assert cls.enable_client.wait_for_service(timeout_sec=5.0)

    @classmethod
    def tearDownClass(cls):
        cls.node.destroy_node()
        rclpy.shutdown()

    def spin_for(self, duration, publish=None):
        deadline = time.monotonic() + duration
        while time.monotonic() < deadline:
            if publish is not None:
                publish()
            rclpy.spin_once(self.node, timeout_sec=0.03)

    def wait_for_output(self, predicate, timeout=2.0, publish=None):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if publish is not None:
                publish()
            rclpy.spin_once(self.node, timeout_sec=0.03)
            if self.outputs and predicate(self.outputs[-1]):
                return self.outputs[-1]
        self.fail("timed out waiting for expected final /cmd_vel")

    @staticmethod
    def is_zero(message):
        return message.linear.x == 0.0 and message.angular.z == 0.0

    def publish_odom(self, x=0.0):
        message = Odometry()
        message.header.stamp = self.node.get_clock().now().to_msg()
        message.header.frame_id = "odom"
        message.child_frame_id = "base_link"
        message.pose.pose.position.x = x
        message.pose.pose.orientation.w = 1.0
        self.last_odom_stamp = message.header.stamp
        self.odom_publisher.publish(message)

    def test_trajectory_reaches_supervisor_and_times_out_to_zero(self):
        self.wait_for_output(self.is_zero)

        safe = Bool()
        safe.data = True
        self.spin_for(0.3, publish=lambda: self.safe_publisher.publish(safe))
        request = SetBool.Request()
        request.data = True
        future = self.enable_client.call_async(request)
        rclpy.spin_until_future_complete(self.node, future, timeout_sec=2.0)
        self.assertTrue(future.done())
        self.assertTrue(future.result().success)

        self.spin_for(0.3, publish=self.publish_odom)
        trajectory = Trajectory()
        trajectory.header.stamp = self.last_odom_stamp
        trajectory.header.frame_id = "base_link"
        trajectory.result_stamp = self.node.get_clock().now().to_msg()
        trajectory.dt = 0.1
        trajectory.sequence_id = 1
        trajectory.instruction_version = 1
        for index, point in enumerate(trajectory.points):
            point.x = 0.2 * index
            point.y = 0.0
            point.yaw = 0.0
        self.trajectory_publisher.publish(trajectory)

        moving = self.wait_for_output(
            lambda message: 0.0 < message.linear.x <= 0.10,
            timeout=2.0,
            publish=self.publish_odom,
        )
        self.assertEqual(moving.linear.y, 0.0)
        self.assertLessEqual(abs(moving.angular.z), 0.20)

        self.wait_for_output(self.is_zero, timeout=1.0)

        # AC-303: the image was captured at x=0, but inference arrives after the
        # robot reached x=0.6. The replacement path must initialize from that
        # compensated position and continue forward instead of chasing P0.
        self.publish_odom(0.0)
        self.spin_for(0.05)
        delayed_image_stamp = self.last_odom_stamp
        self.spin_for(0.10, publish=lambda: self.publish_odom(0.6))

        delayed = Trajectory()
        delayed.header.stamp = delayed_image_stamp
        delayed.header.frame_id = "base_link"
        delayed.result_stamp = self.node.get_clock().now().to_msg()
        delayed.dt = 0.1
        delayed.sequence_id = 2
        delayed.instruction_version = 1
        for index, point in enumerate(delayed.points):
            point.x = 0.2 * index
            point.y = 0.0
            point.yaw = 0.0
        self.trajectory_publisher.publish(delayed)

        compensated_motion = self.wait_for_output(
            lambda message: 0.0 < message.linear.x <= 0.10,
            timeout=0.4,
            publish=lambda: self.publish_odom(0.6),
        )
        self.assertEqual(compensated_motion.linear.y, 0.0)
        self.wait_for_output(self.is_zero, timeout=1.0)

        # AC-305: a path entirely behind the robot may retain a bounded forward
        # deceleration command while turning, but it must never emit reverse speed
        # when two_way_drive=false.
        self.spin_for(0.10, publish=lambda: self.publish_odom(0.6))
        behind = Trajectory()
        behind.header.stamp = self.last_odom_stamp
        behind.header.frame_id = "base_link"
        behind.result_stamp = self.node.get_clock().now().to_msg()
        behind.dt = 0.1
        behind.sequence_id = 3
        behind.instruction_version = 1
        for index, point in enumerate(behind.points):
            point.x = -0.2 * index
            point.y = 0.0
            point.yaw = 0.0
        self.outputs.clear()
        self.trajectory_publisher.publish(behind)
        turning = self.wait_for_output(
            lambda message: abs(message.angular.z) > 0.01,
            timeout=0.4,
            publish=lambda: self.publish_odom(0.6),
        )
        self.assertGreaterEqual(turning.linear.x, 0.0)
        self.assertLessEqual(turning.linear.x, 0.10)
        self.spin_for(0.2, publish=lambda: self.publish_odom(0.6))
        self.assertTrue(self.outputs)
        self.assertTrue(all(message.linear.x >= 0.0 for message in self.outputs))
