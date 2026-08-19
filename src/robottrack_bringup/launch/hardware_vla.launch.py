from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    share = Path(get_package_share_directory("robottrack_bringup"))
    rtsp_url = LaunchConfiguration("rtsp_url")
    model_dir = LaunchConfiguration("model_dir")
    policy_dir = LaunchConfiguration("policy_dir")
    camera_fps = LaunchConfiguration("camera_fps")

    return LaunchDescription(
        [
            DeclareLaunchArgument("rtsp_url", default_value=""),
            DeclareLaunchArgument(
                "model_dir", default_value="/opt/robottrack/model/rk1828"
            ),
            DeclareLaunchArgument(
                "policy_dir", default_value="/opt/robottrack/model/policy"
            ),
            DeclareLaunchArgument("camera_fps", default_value="10.0"),
            Node(
                package="rkros_vcam",
                executable="rkros_vcam",
                name="rkros_vcam",
                output="screen",
                parameters=[
                    {
                        "image_dir": rtsp_url,
                        "pub_fps": ParameterValue(camera_fps, value_type=float),
                        "topic": "/rkros/vcam/image_raw:rgb:sensor",
                    }
                ],
            ),
            Node(
                package="robottrack_runtime",
                executable="robottrack_runtime_node",
                name="robottrack_runtime",
                output="screen",
                parameters=[
                    str(share / "config" / "robottrack_runtime.yaml"),
                    {
                        "engine_backend": "rknn",
                        "model_dir": model_dir,
                        "policy_dir": policy_dir,
                    },
                ],
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(
                    str(share / "launch" / "safe_control.launch.py")
                )
            ),
        ]
    )
