from pathlib import Path
import re
import unittest


PACKAGE_DIR = Path(__file__).resolve().parents[1]


class ControllerNodeSafetyContractTest(unittest.TestCase):
    def test_node_uses_strict_trajectory_and_odom_gates(self) -> None:
        source = (PACKAGE_DIR / "src" / "path_follower_node.cpp").read_text(
            encoding="utf-8"
        )

        required_calls = (
            "ValidateTrajectory(",
            "trajectory_order_tracker_.Check(",
            "odom_buffer_->SampleAt(",
            "odom_buffer_->IsFresh(",
            "lookahead_tracker_.SetPath(",
            "lookahead_tracker_.Compute(",
            "ComputeAdaptiveLookahead(",
        )
        for call in required_calls:
            self.assertIn(call, source)

        self.assertNotIn("using latest odom as fallback", source)
        self.assertRegex(
            source,
            re.compile(
                r"if \(!odom_buffer_->SampleAt\(input\.image_stamp_sec, ref\)\)"
                r"\s*\{\s*path_init_ = false;",
                re.MULTILINE,
            ),
        )

    def test_deployed_limits_match_first_hardware_gate(self) -> None:
        configs = (
            PACKAGE_DIR / "config" / "path_follower.yaml",
            PACKAGE_DIR.parent / "robottrack_bringup" / "config" / "trajectory_controller.yaml",
        )
        for config in configs:
            text = config.read_text(encoding="utf-8")
            self.assertIn("max_speed: 0.10", text)
            self.assertIn("max_yaw_rate_deg: 11.4591559", text)
            self.assertIn("odom_timeout: 0.20", text)

    def test_cmake_builds_and_tests_safety_core(self) -> None:
        cmake = (PACKAGE_DIR / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("add_library(controller_safety", cmake)
        self.assertIn("add_library(polyline_lookahead", cmake)
        self.assertIn(
            "target_link_libraries(path_follower_node controller_safety polyline_lookahead)",
            cmake,
        )
        self.assertIn("add_executable(controller_safety_test", cmake)
        self.assertIn("add_executable(polyline_lookahead_test", cmake)
        self.assertIn("ament_add_pytest_test(controller_node_contract_test", cmake)


if __name__ == "__main__":
    unittest.main()
