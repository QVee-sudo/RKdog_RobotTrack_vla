# robottrack_sim

Lite3 + Gazebo Classic 的 RobotTrack VLA 仿真覆盖包。它不复制或修改 `rl_sar`，
而是在 `lite3_description` 之上增加前视 RGB 相机、P3D 真值里程计、局部
`/leg_odom2` 适配、可辨识的走廊场景，以及可选的 Mock VLA 完整控制链。

## 外部基线

- Ubuntu 22.04 / ROS 2 Humble / Gazebo 11。
- `fan-ziqi/rl_sar` 固定为 `v3.2.0` 对应提交
  `766d97cc1cc9e5fa6c3873d6fc249d8f71860e35`，见 `third_party.repos`。
- Gazebo Classic 仅作为当前 Humble/Lite3 的短期仿真基线。

## 主要接口

| 接口 | 类型 | 说明 |
|---|---|---|
| `/rkros/vcam/image_raw` | `sensor_msgs/msg/Image` | 640×480 RGB，10 Hz |
| `/rkros/vcam/camera_info` | `sensor_msgs/msg/CameraInfo` | 仿真相机内参 |
| `/robottrack_sim/ground_truth` | `nav_msgs/msg/Odometry` | Gazebo P3D 原始真值 |
| `/leg_odom2` | `nav_msgs/msg/Odometry` | 首帧归零后的项目里程计合同 |
| `/robottrack_sim/reset_odom` | `std_srvs/srv/Trigger` | 下一有效帧重置局部原点 |
| `/cmd_vel` | `geometry_msgs/msg/Twist` | 由安全监督器输出、`rl_sim` 消费 |

## Linux 构建

先按 `docs/Lite3视觉VLA仿真环境搭建.md` 构建并 source `rl_sar v3.2.0`，再构建本项目：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash
cd ~/RKdog_RobotTrack_vla/rkros_ws
rosdep install --from-paths src --ignore-src -r -y \
  --skip-keys "rl_sar lite3_description"
colcon build --symlink-install
source install/setup.bash
```

## 启动

终端 A：

```bash
ros2 launch robottrack_sim lite3_vla_sim.launch.py runtime_backend:=mock
```

终端 B 必须单独运行交互式步态程序：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash
ros2 run rl_sar rl_sim
```

在 `rl_sim` 终端按 `N` 进入 navigation mode。安全监督器默认 disabled/unsafe，
确认图像、里程计和轨迹正常后，才发布 `robot_safe` 并调用 enable 服务。

基础仿真排障时可关闭 VLA：

```bash
ros2 launch robottrack_sim lite3_vla_sim.launch.py start_vla:=false
```

## 当前验证状态

本包在 Windows 仓库维护机上只执行不依赖 ROS/Gazebo 的 Python 数学与静态合同测试。
ROS 2 构建、Xacro 展开、Gazebo 插件加载、相机画面、里程计频率和闭环运动必须在
Linux 开发机按手册的 G0～G5 门逐项验证，不能标记为本机已运行。
