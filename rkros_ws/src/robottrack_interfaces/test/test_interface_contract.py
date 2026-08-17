from pathlib import Path
import unittest
import xml.etree.ElementTree as ET


PACKAGE_ROOT = Path(__file__).resolve().parents[1]


def message_fields(name: str) -> list[str]:
    content = (PACKAGE_ROOT / "msg" / name).read_text(encoding="utf-8")
    return [
        line.strip()
        for line in content.splitlines()
        if line.strip() and not line.lstrip().startswith("#")
    ]


class InterfaceContractTest(unittest.TestCase):
    def test_trajectory_fields_are_fixed_and_ordered(self) -> None:
        self.assertEqual(
            message_fields("Trajectory.msg"),
            [
                "std_msgs/Header header",
                "builtin_interfaces/Time result_stamp",
                "float64 dt",
                "TrajectoryPoint[8] points",
                "float64 inference_sec",
                "uint64 sequence_id",
                "uint64 instruction_version",
            ],
        )

    def test_trajectory_point_uses_double_precision_planar_pose(self) -> None:
        self.assertEqual(
            message_fields("TrajectoryPoint.msg"),
            ["float64 x", "float64 y", "float64 yaw"],
        )

    def test_ac101_instruction_is_versioned(self) -> None:
        self.assertEqual(
            message_fields("Instruction.msg"),
            ["uint64 version", "string text"],
        )

    def test_cmake_registers_both_messages(self) -> None:
        cmake = (PACKAGE_ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn('"msg/TrajectoryPoint.msg"', cmake)
        self.assertIn('"msg/Trajectory.msg"', cmake)
        self.assertIn('"msg/Instruction.msg"', cmake)

    def test_manifest_declares_interface_dependencies(self) -> None:
        package = ET.parse(PACKAGE_ROOT / "package.xml").getroot()
        dependencies = {
            element.text.strip()
            for element in package
            if element.tag in {"build_depend", "exec_depend", "depend"}
            and element.text
        }
        self.assertTrue(
            {"rosidl_default_generators", "rosidl_default_runtime", "builtin_interfaces", "std_msgs"}
            <= dependencies
        )


if __name__ == "__main__":
    unittest.main()
