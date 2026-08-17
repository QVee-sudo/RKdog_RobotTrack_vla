import time
import unittest

from ament_index_python.packages import get_package_share_directory
import launch
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
import launch_testing
import pytest
import rclpy
from diagnostic_msgs.msg import DiagnosticArray
from geometry_msgs.msg import Twist
from nav_msgs.msg import Odometry
from rclpy.qos import DurabilityPolicy, QoSProfile, ReliabilityPolicy
from robottrack_interfaces.msg import Instruction, Trajectory
from sensor_msgs.msg import Image
from std_msgs.msg import Bool
from std_srvs.srv import SetBool


@pytest.mark.launch_test
def generate_test_description():
    launch_file = (
        get_package_share_directory("robottrack_bringup")
        + "/launch/mock_vla.launch.py"
    )
    return launch.LaunchDescription(
        [
            IncludeLaunchDescription(PythonLaunchDescriptionSource(launch_file)),
            launch_testing.actions.ReadyToTest(),
        ]
    )


class TestMockVlaLoop(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        rclpy.init()
        cls.node = rclpy.create_node("mock_vla_loop_test")
        cls.odom_pub = cls.node.create_publisher(Odometry, "/leg_odom2", 10)
        cls.image_pub = cls.node.create_publisher(Image, "/rkros/vcam/image_raw", 10)
        cls.instruction_pub = cls.node.create_publisher(
            Instruction, "/robottrack/instruction", 10
        )
        cls.safe_pub = cls.node.create_publisher(Bool, "/robottrack/robot_safe", 10)
        motion_qos = QoSProfile(
            depth=1,
            reliability=ReliabilityPolicy.BEST_EFFORT,
            durability=DurabilityPolicy.VOLATILE,
        )
        cls.outputs = []
        cls.trajectories = []
        cls.statuses = []
        cls.subscriptions = [
            cls.node.create_subscription(
                Twist, "/cmd_vel", lambda msg: cls.outputs.append(msg), motion_qos
            ),
            cls.node.create_subscription(
                Trajectory,
                "/robottrack/trajectory",
                lambda msg: cls.trajectories.append(msg),
                10,
            ),
            cls.node.create_subscription(
                DiagnosticArray,
                "/robottrack/runtime_status",
                lambda msg: cls.statuses.append(msg),
                10,
            ),
        ]
        cls.enable_client = cls.node.create_client(SetBool, "/robottrack/enable")
        assert cls.enable_client.wait_for_service(timeout_sec=5.0)

    @classmethod
    def tearDownClass(cls):
        cls.node.destroy_node()
        rclpy.shutdown()

    @staticmethod
    def is_zero(message):
        return message.linear.x == 0.0 and message.angular.z == 0.0

    def publish_odom(self):
        message = Odometry()
        message.header.stamp = self.node.get_clock().now().to_msg()
        message.header.frame_id = "odom"
        message.child_frame_id = "base_link"
        message.pose.pose.orientation.w = 1.0
        self.last_odom_stamp = message.header.stamp
        self.odom_pub.publish(message)

    def publish_runtime_input(self):
        instruction = Instruction()
        instruction.version = 1
        instruction.text = "follow the person"
        self.instruction_pub.publish(instruction)
        image = Image()
        image.header.stamp = self.last_odom_stamp
        image.height = 384
        image.width = 384
        image.encoding = "rgb8"
        image.step = 384 * 3
        image.data = bytes(image.step * image.height)
        self.image_pub.publish(image)

    def spin_for(self, duration, publish_runtime=False):
        deadline = time.monotonic() + duration
        while time.monotonic() < deadline:
            self.publish_odom()
            if publish_runtime:
                self.publish_runtime_input()
            rclpy.spin_once(self.node, timeout_sec=0.03)

    def wait_for_output(self, predicate, timeout, publish_runtime=False):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.publish_odom()
            if publish_runtime:
                self.publish_runtime_input()
            rclpy.spin_once(self.node, timeout_sec=0.03)
            if self.outputs and predicate(self.outputs[-1]):
                return self.outputs[-1]
        self.fail("timed out waiting for expected /cmd_vel")

    def test_ac105_mock_runtime_reaches_controller_and_times_out_to_zero(self):
        self.wait_for_output(self.is_zero, timeout=2.0)
        safe = Bool()
        safe.data = True
        self.spin_for(0.3)
        self.safe_pub.publish(safe)
        self.spin_for(0.2)
        request = SetBool.Request()
        request.data = True
        future = self.enable_client.call_async(request)
        rclpy.spin_until_future_complete(self.node, future, timeout_sec=2.0)
        self.assertTrue(future.done())
        self.assertTrue(future.result().success)

        moving = self.wait_for_output(
            lambda msg: 0.0 < msg.linear.x <= 0.10,
            timeout=3.0,
            publish_runtime=True,
        )
        deadline = time.monotonic() + 1.0
        while time.monotonic() < deadline and (not self.trajectories or not self.statuses):
            self.publish_odom()
            self.publish_runtime_input()
            rclpy.spin_once(self.node, timeout_sec=0.03)
        self.assertEqual(moving.linear.y, 0.0)
        self.assertLessEqual(abs(moving.angular.z), 0.20)
        self.assertTrue(self.trajectories)
        self.assertEqual(self.trajectories[-1].instruction_version, 1)
        self.assertTrue(self.statuses)

        # Drain trajectories that were already published while the test was waiting
        # on /cmd_vel; after this point no new image is submitted to the runtime.
        self.spin_for(0.25, publish_runtime=False)
        trajectory_count = len(self.trajectories)
        self.wait_for_output(self.is_zero, timeout=1.5, publish_runtime=False)
        self.assertEqual(len(self.trajectories), trajectory_count)
