from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    share = Path(get_package_share_directory("robottrack_bringup"))
    return LaunchDescription(
        [
            Node(
                package="trajectory_controller",
                executable="path_follower_node",
                name="path_follower_node",
                output="screen",
                parameters=[str(share / "config" / "trajectory_controller.yaml")],
            ),
            Node(
                package="command_supervisor",
                executable="command_supervisor_node",
                name="command_supervisor",
                output="screen",
                parameters=[str(share / "config" / "command_supervisor.yaml")],
            ),
        ]
    )
