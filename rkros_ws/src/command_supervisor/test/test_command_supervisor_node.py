import time
import unittest

import launch
import launch_ros.actions
import launch_testing
import pytest
import rclpy
from geometry_msgs.msg import Twist
from rclpy.qos import DurabilityPolicy, QoSProfile, ReliabilityPolicy
from std_msgs.msg import Bool
from std_srvs.srv import SetBool, Trigger


@pytest.mark.launch_test
def generate_test_description():
    supervisor = launch_ros.actions.Node(
        package="command_supervisor",
        executable="command_supervisor_node",
        parameters=[{"command_timeout": 0.20, "publish_rate_hz": 20.0}],
        output="screen",
    )
    return (
        launch.LaunchDescription(
            [supervisor, launch_testing.actions.ReadyToTest()]
        ),
        {"supervisor": supervisor},
    )


class TestCommandSupervisorNode(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        rclpy.init()
        cls.node = rclpy.create_node("command_supervisor_integration_test")
        motion_qos = QoSProfile(
            depth=1,
            reliability=ReliabilityPolicy.BEST_EFFORT,
            durability=DurabilityPolicy.VOLATILE,
        )
        cls.raw_publisher = cls.node.create_publisher(
            Twist, "/robottrack/cmd_vel_raw", motion_qos
        )
        cls.handle_publisher = cls.node.create_publisher(
            Twist, "/handle_state", motion_qos
        )
        cls.safe_publisher = cls.node.create_publisher(
            Bool, "/robottrack/robot_safe", 10
        )
        cls.estop_publisher = cls.node.create_publisher(
            Bool, "/robottrack/emergency_stop", 10
        )
        cls.outputs = []
        cls.output_subscription = cls.node.create_subscription(
            Twist, "/cmd_vel", lambda message: cls.outputs.append(message), motion_qos
        )
        cls.enable_client = cls.node.create_client(SetBool, "/robottrack/enable")
        cls.reset_client = cls.node.create_client(
            Trigger, "/robottrack/reset_emergency_stop"
        )
        assert cls.enable_client.wait_for_service(timeout_sec=5.0)
        assert cls.reset_client.wait_for_service(timeout_sec=5.0)

    @classmethod
    def tearDownClass(cls):
        cls.node.destroy_node()
        rclpy.shutdown()

    def wait_for_output(self, predicate, timeout=2.0, publish=None):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if publish is not None:
                publish()
            rclpy.spin_once(self.node, timeout_sec=0.05)
            if self.outputs and predicate(self.outputs[-1]):
                return self.outputs[-1]
        self.fail("timed out waiting for expected /cmd_vel")

    def call(self, client, request):
        future = client.call_async(request)
        rclpy.spin_until_future_complete(self.node, future, timeout_sec=2.0)
        self.assertTrue(future.done())
        return future.result()

    @staticmethod
    def is_zero(message):
        return (
            message.linear.x == 0.0
            and message.linear.y == 0.0
            and message.angular.z == 0.0
        )

    def test_safety_transitions_and_manual_takeover(self):
        self.wait_for_output(self.is_zero)

        safe = Bool()
        safe.data = True
        for _ in range(3):
            self.safe_publisher.publish(safe)
            rclpy.spin_once(self.node, timeout_sec=0.05)

        enable = SetBool.Request()
        enable.data = True
        self.assertTrue(self.call(self.enable_client, enable).success)

        raw = Twist()
        raw.linear.x = 0.5
        raw.angular.z = 0.5
        bounded = self.wait_for_output(
            lambda message: message.linear.x == 0.10 and message.angular.z == 0.20,
            publish=lambda: self.raw_publisher.publish(raw),
        )
        self.assertEqual(bounded.linear.y, 0.0)

        self.wait_for_output(self.is_zero, timeout=1.0)

        self.assertTrue(self.call(self.enable_client, enable).success)
        self.wait_for_output(
            lambda message: message.linear.x == 0.10,
            publish=lambda: self.raw_publisher.publish(raw),
        )

        handle = Twist()
        handle.linear.x = 0.2
        self.wait_for_output(
            self.is_zero,
            publish=lambda: self.handle_publisher.publish(handle),
        )
        handle.linear.x = 0.0
        for _ in range(3):
            self.handle_publisher.publish(handle)
            rclpy.spin_once(self.node, timeout_sec=0.05)
        self.wait_for_output(
            self.is_zero,
            publish=lambda: self.raw_publisher.publish(raw),
        )
        self.assertTrue(self.call(self.enable_client, enable).success)
        self.wait_for_output(
            lambda message: message.linear.x == 0.10,
            publish=lambda: self.raw_publisher.publish(raw),
        )

        estop = Bool()
        estop.data = True
        self.wait_for_output(
            self.is_zero,
            publish=lambda: self.estop_publisher.publish(estop),
        )
        self.assertFalse(self.call(self.enable_client, enable).success)
        self.assertTrue(self.call(self.reset_client, Trigger.Request()).success)
        self.wait_for_output(
            self.is_zero,
            publish=lambda: self.raw_publisher.publish(raw),
        )
        self.assertTrue(self.call(self.enable_client, enable).success)
        self.wait_for_output(
            lambda message: message.linear.x == 0.10,
            publish=lambda: self.raw_publisher.publish(raw),
        )
