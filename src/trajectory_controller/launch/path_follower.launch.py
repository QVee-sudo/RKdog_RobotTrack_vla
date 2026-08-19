import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    pkg_dir = get_package_share_directory("trajectory_controller")
    config_file = os.path.join(pkg_dir, "config", "path_follower.yaml")

    path_follower_node = Node(
        package="trajectory_controller",
        executable="path_follower_node",
        name="path_follower_node",
        output="screen",
        parameters=[config_file],
    )

    return LaunchDescription([path_follower_node])
