from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, RegisterEventHandler
from launch.conditions import IfCondition
from launch.event_handlers import OnProcessExit
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import Command, LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    sim_share = Path(get_package_share_directory("robottrack_sim"))
    bringup_share = Path(get_package_share_directory("robottrack_bringup"))

    world = LaunchConfiguration("world")
    gui = LaunchConfiguration("gui")
    verbose = LaunchConfiguration("verbose")
    use_sim_time = LaunchConfiguration("use_sim_time")
    start_joy = LaunchConfiguration("start_joy")
    start_vla = LaunchConfiguration("start_vla")
    runtime_backend = LaunchConfiguration("runtime_backend")

    xacro_file = PathJoinSubstitution(
        [FindPackageShare("robottrack_sim"), "urdf", "lite3_vla.urdf.xacro"]
    )
    robot_description = ParameterValue(
        Command(["xacro ", xacro_file]), value_type=str
    )
    sim_time_parameter = ParameterValue(use_sim_time, value_type=bool)

    robot_state_publisher = Node(
        package="robot_state_publisher",
        executable="robot_state_publisher",
        output="screen",
        parameters=[
            {"robot_description": robot_description, "use_sim_time": sim_time_parameter}
        ],
    )

    gazebo = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            str(Path(get_package_share_directory("gazebo_ros")) / "launch" / "gazebo.launch.py")
        ),
        launch_arguments={
            "world": world,
            "gui": gui,
            "verbose": verbose,
        }.items(),
    )

    spawn_entity = Node(
        package="gazebo_ros",
        executable="spawn_entity.py",
        output="screen",
        arguments=[
            "-topic",
            "/robot_description",
            "-entity",
            "robot_model",
            "-x",
            "0.0",
            "-y",
            "0.0",
            "-z",
            "0.65",
        ],
    )

    joint_state_broadcaster = Node(
        package="controller_manager",
        executable="spawner",
        arguments=["joint_state_broadcaster"],
        output="screen",
    )

    start_joint_state_after_spawn = RegisterEventHandler(
        OnProcessExit(
            target_action=spawn_entity,
            on_exit=[joint_state_broadcaster],
        )
    )

    parameter_blackboard = Node(
        package="demo_nodes_cpp",
        executable="parameter_blackboard",
        name="param_node",
        output="screen",
        parameters=[
            {
                "robot_name": "lite3",
                "gazebo_model_name": "lite3_gazebo",
                "use_sim_time": sim_time_parameter,
            }
        ],
    )

    joy = Node(
        package="joy",
        executable="joy_node",
        output="screen",
        condition=IfCondition(start_joy),
        parameters=[{"deadzone": 0.1, "autorepeat_rate": 0.0}],
    )

    odom_reframer = Node(
        package="robottrack_sim",
        executable="odom_reframer",
        name="odom_reframer",
        output="screen",
        parameters=[str(sim_share / "config" / "sim.yaml"), {"use_sim_time": sim_time_parameter}],
    )

    runtime = Node(
        package="robottrack_runtime",
        executable="robottrack_runtime_node",
        name="robottrack_runtime",
        output="screen",
        condition=IfCondition(start_vla),
        parameters=[
            str(bringup_share / "config" / "robottrack_runtime.yaml"),
            {
                "engine_backend": ParameterValue(runtime_backend, value_type=str),
                "use_sim_time": sim_time_parameter,
            },
        ],
    )

    controller = Node(
        package="trajectory_controller",
        executable="path_follower_node",
        name="path_follower_node",
        output="screen",
        condition=IfCondition(start_vla),
        parameters=[
            str(bringup_share / "config" / "trajectory_controller.yaml"),
            {"use_sim_time": sim_time_parameter},
        ],
    )

    supervisor = Node(
        package="command_supervisor",
        executable="command_supervisor_node",
        name="command_supervisor",
        output="screen",
        condition=IfCondition(start_vla),
        parameters=[
            str(bringup_share / "config" / "command_supervisor.yaml"),
            {"use_sim_time": sim_time_parameter},
        ],
    )

    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "world",
                default_value=str(sim_share / "worlds" / "robottrack_corridor.world"),
            ),
            DeclareLaunchArgument("gui", default_value="true"),
            DeclareLaunchArgument("verbose", default_value="false"),
            DeclareLaunchArgument("use_sim_time", default_value="true"),
            DeclareLaunchArgument("start_joy", default_value="false"),
            DeclareLaunchArgument("start_vla", default_value="true"),
            DeclareLaunchArgument("runtime_backend", default_value="mock"),
            robot_state_publisher,
            gazebo,
            spawn_entity,
            start_joint_state_after_spawn,
            parameter_blackboard,
            joy,
            odom_reframer,
            runtime,
            controller,
            supervisor,
        ]
    )
