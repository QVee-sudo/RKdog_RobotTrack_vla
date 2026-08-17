import time
import unittest

import launch
import launch_testing
import pytest
import rclpy
from diagnostic_msgs.msg import DiagnosticArray
from launch_ros.actions import Node
from robottrack_interfaces.msg import Instruction, Trajectory
from sensor_msgs.msg import Image


def runtime_node(name, prefix, backend, fault_mode="none", delay_ms=0):
    return Node(
        package="robottrack_runtime",
        executable="robottrack_runtime_node",
        name=name,
        output="screen",
        parameters=[
            {
                "engine_backend": backend,
                "mock_fault_mode": fault_mode,
                "mock_delay_ms": delay_ms,
                "status_rate_hz": 20.0,
            }
        ],
        remappings=[
            ("/rkros/vcam/image_raw", f"/{prefix}/image"),
            ("/robottrack/instruction", f"/{prefix}/instruction"),
            ("/robottrack/trajectory", f"/{prefix}/trajectory"),
            ("/robottrack/runtime_status", f"/{prefix}/status"),
        ],
    )


@pytest.mark.launch_test
def generate_test_description():
    return launch.LaunchDescription(
        [
            runtime_node("runtime_failure", "failure", "mock", "failure"),
            runtime_node("runtime_invalid", "invalid", "mock"),
            runtime_node("runtime_slow", "slow", "mock", delay_ms=150),
            runtime_node("runtime_rknn_unavailable", "rknn", "rknn"),
            launch_testing.actions.ReadyToTest(),
        ]
    )


class TestRuntimeFaults(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        rclpy.init()
        cls.node = rclpy.create_node("runtime_faults_test")
        prefixes = ("failure", "invalid", "slow", "rknn")
        cls.trajectories = {prefix: [] for prefix in prefixes}
        cls.statuses = {prefix: [] for prefix in prefixes}
        cls.publishers = {}
        cls.subscriptions = []
        for prefix in prefixes:
            cls.publishers[(prefix, "instruction")] = cls.node.create_publisher(
                Instruction, f"/{prefix}/instruction", 10
            )
            cls.publishers[(prefix, "image")] = cls.node.create_publisher(
                Image, f"/{prefix}/image", 10
            )
            cls.subscriptions.append(
                cls.node.create_subscription(
                    Trajectory,
                    f"/{prefix}/trajectory",
                    lambda msg, key=prefix: cls.trajectories[key].append(msg),
                    10,
                )
            )
            cls.subscriptions.append(
                cls.node.create_subscription(
                    DiagnosticArray,
                    f"/{prefix}/status",
                    lambda msg, key=prefix: cls.statuses[key].append(msg),
                    10,
                )
            )

    @classmethod
    def tearDownClass(cls):
        cls.node.destroy_node()
        rclpy.shutdown()

    def publish_input(self, prefix):
        instruction = Instruction()
        instruction.version = 1
        instruction.text = "follow the person"
        self.publishers[(prefix, "instruction")].publish(instruction)

        image = Image()
        image.header.stamp = self.node.get_clock().now().to_msg()
        image.height = 384
        image.width = 384
        image.encoding = "rgb8"
        image.step = 384 * 3
        image.data = bytes(image.step * image.height)
        self.publishers[(prefix, "image")].publish(image)

    def spin_with_inputs(self, prefix, duration=1.0):
        deadline = time.monotonic() + duration
        while time.monotonic() < deadline:
            self.publish_input(prefix)
            rclpy.spin_once(self.node, timeout_sec=0.03)

    def spin_with_invalid_inputs(self, prefix, duration=0.8):
        deadline = time.monotonic() + duration
        while time.monotonic() < deadline:
            instruction = Instruction()
            instruction.version = 1
            instruction.text = "follow the person"
            self.publishers[(prefix, "instruction")].publish(instruction)
            image = Image()
            image.header.stamp = self.node.get_clock().now().to_msg()
            image.height = 240
            image.width = 320
            image.encoding = "mono8"
            image.step = 320
            image.data = bytes(image.step * image.height)
            self.publishers[(prefix, "image")].publish(image)
            rclpy.spin_once(self.node, timeout_sec=0.03)

    @staticmethod
    def values(status):
        if not status.status:
            return {}
        return {item.key: item.value for item in status.status[0].values}

    def test_ac103_slow_engine_replaces_pending_frames(self):
        self.spin_with_inputs("slow", duration=1.2)
        self.assertTrue(self.trajectories["slow"])
        self.assertTrue(self.statuses["slow"])
        values = self.values(self.statuses["slow"][-1])
        self.assertGreater(int(values.get("replaced_frames", "0")), 0)

    def test_ac104_invalid_image_is_rejected_before_inference(self):
        self.spin_with_invalid_inputs("invalid")
        self.assertEqual(self.trajectories["invalid"], [])
        self.assertTrue(self.statuses["invalid"])
        values = self.values(self.statuses["invalid"][-1])
        self.assertEqual(values.get("last_reject_reason"), "image_conversion")
        self.assertGreater(int(values.get("conversion_failures", "0")), 0)

    def test_ac105_mock_inference_failure_is_fail_closed(self):
        self.spin_with_inputs("failure")
        self.assertEqual(self.trajectories["failure"], [])
        self.assertTrue(self.statuses["failure"])
        values = self.values(self.statuses["failure"][-1])
        self.assertEqual(values.get("backend"), "mock")
        self.assertEqual(values.get("ready"), "false")
        self.assertGreater(int(values.get("engine_failures", "0")), 0)

    def test_ac106_unavailable_rknn_backend_is_observable_and_fail_closed(self):
        self.spin_with_inputs("rknn")
        self.assertEqual(self.trajectories["rknn"], [])
        self.assertTrue(self.statuses["rknn"])
        values = self.values(self.statuses["rknn"][-1])
        self.assertEqual(values.get("backend"), "rknn_unavailable")
        self.assertEqual(values.get("ready"), "false")
        self.assertIn("unavailable", values.get("last_error", "").lower())
