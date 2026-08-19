import re
from pathlib import Path
import xml.etree.ElementTree as ET


PACKAGE_ROOT = Path(__file__).resolve().parents[1]


def read(relative_path):
    return (PACKAGE_ROOT / relative_path).read_text(encoding="utf-8")


def test_package_manifest_and_external_version_lock_are_present():
    root = ET.parse(PACKAGE_ROOT / "package.xml").getroot()
    assert root.findtext("name") == "robottrack_sim"
    dependencies = {node.text for node in root.findall("exec_depend")}
    assert {"gazebo_ros", "gazebo_plugins", "lite3_description", "rl_sar"} <= dependencies
    lock = read("third_party.repos")
    assert "https://github.com/fan-ziqi/rl_sar.git" in lock
    assert "version: 766d97cc1cc9e5fa6c3873d6fc249d8f71860e35" in lock


def test_overlay_adds_camera_and_ground_truth_without_editing_upstream():
    robot = read("urdf/lite3_vla.urdf.xacro")
    camera = read("urdf/front_camera.gazebo.xacro")
    assert "$(find lite3_description)/urdf/lite3.urdf" in robot
    assert "libgazebo_ros_p3d.so" in robot
    assert "<body_name>TORSO</body_name>" in robot
    assert "<remapping>odom:=ground_truth</remapping>" in robot
    assert "libgazebo_ros_camera.so" in camera
    assert "<namespace>/rkros/vcam</namespace>" in camera
    assert "<width>640</width>" in camera
    assert "<height>480</height>" in camera
    assert "<update_rate>10.0</update_rate>" in camera


def test_launch_exposes_complete_mock_vla_chain_and_sim_time():
    launch = read("launch/lite3_vla_sim.launch.py")
    assert 'DeclareLaunchArgument("start_vla", default_value="true")' in launch
    assert 'DeclareLaunchArgument("runtime_backend", default_value="mock")' in launch
    assert '"robot_name": "lite3"' in launch
    assert 'package="robottrack_runtime"' in launch
    assert 'package="trajectory_controller"' in launch
    assert 'package="command_supervisor"' in launch
    assert '"use_sim_time": sim_time_parameter' in launch
    assert 'executable="odom_reframer"' in launch
    assert 'executable="rl_sim"' not in launch


def test_odom_contract_is_explicit_and_portable():
    config = read("config/sim.yaml")
    node = read("robottrack_sim/odom_reframer.py")
    assert 'input_topic: "/robottrack_sim/ground_truth"' in config
    assert 'output_topic: "/leg_odom2"' in config
    assert 'odom_frame: "odom"' in config
    assert 'base_frame: "base_link"' in config
    assert '"/robottrack_sim/reset_odom"' in node
    all_text = "\n".join(
        path.read_text(encoding="utf-8")
        for path in PACKAGE_ROOT.rglob("*")
        if path.is_file() and path.suffix not in {".pyc"}
    )
    assert re.search(r"[A-Za-z]:\\", all_text) is None
