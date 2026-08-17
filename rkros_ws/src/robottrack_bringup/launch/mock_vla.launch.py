from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch_ros.actions import Node


def generate_launch_description():
    share = Path(get_package_share_directory("robottrack_bringup"))
    return LaunchDescription(
        [
            Node(
                package="robottrack_runtime",
                executable="robottrack_runtime_node",
                name="robottrack_runtime",
                output="screen",
                parameters=[str(share / "config" / "robottrack_runtime.yaml")],
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(
                    str(share / "launch" / "safe_control.launch.py")
                )
            ),
        ]
    )
