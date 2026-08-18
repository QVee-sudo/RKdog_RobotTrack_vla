# rkros_ws

机器狗 VLA 的 ROS 2 / RKROS 构建工作空间。

## 构建（Ubuntu 端）

```bash
# 1. source RKROS / ROS 2 Humble underlay
source /opt/ros/humble/setup.bash
# 2. 安装缺失依赖后构建
cd rkros_ws
rosdep install --from-paths src --ignore-src -r -y \
  --skip-keys "rl_sar lite3_description"
colcon build --symlink-install
source install/setup.bash
```

## 包划分

| 包 | 职责 |
|---|---|
| robottrack_interfaces | 首版轨迹消息；指令、状态与控制服务随对应功能补充 |
| robottrack_runtime | 常驻 RKNN 推理 + Instruction Manager |
| trajectory_controller | 低频轨迹 -> 20~50Hz cmd_vel_raw |
| command_supervisor | 安全仲裁与唯一 /cmd_vel 出口 |
| robottrack_bringup | launch 与参数配置 |
| robottrack_sim | Lite3 相机派生描述、仿真里程计、场景与总启动 |

细节见 `docs/MiniCPM_RobotTrack_RKROS部署方案.md`。

## 当前进度

- `robottrack_interfaces`：消息契约已完成 Humble 编译与 4 项契约测试。
- `trajectory_controller`：采用 image-time odom 补偿 + 连续折线投影/插值，按弧长单调推进并使用 0.10～0.20 m 自适应前视；Humble 编译、12 项纯核心测试和 3 项节点契约测试通过。
- `command_supervisor`：ROS 节点与安全核心已实现；默认 disabled/unsafe，支持 watchdog、急停锁存、显式复位/使能和手柄接管。
- `robottrack_bringup`：安全 launch 只启动 controller + supervisor；合成 trajectory/odom 闭环测试通过。
- `robottrack_runtime`：VLA-owned 五模型常驻 RKNN3 Engine、资产校验、31 帧历史、
  指令缓存和任意 RGB/BGR 尺寸 bicubic 输入已实现；Host 默认 fail-closed，板端显式启用。
- `robottrack_sim`：源码、外部版本锁、相机/里程计合同、走廊世界和 Mock VLA 总启动已就绪；
  当前 Windows 维护机仅执行静态测试，ROS/Gazebo 动态验证留给 Linux 开发机。

## 首个可构建验证

在 Ubuntu ROS 2 Humble / RKROS underlay 下：

```bash
cd rkros_ws
rosdep install --from-paths src --ignore-src -r -y \
  --skip-keys "rl_sar lite3_description"
colcon build --symlink-install --packages-select robottrack_interfaces trajectory_controller command_supervisor robottrack_bringup
source install/setup.bash
colcon test --packages-select robottrack_interfaces trajectory_controller command_supervisor robottrack_bringup
colcon test-result --verbose
ros2 launch robottrack_bringup safe_control.launch.py
```

Lite3 `/leg_odom2` 已改用 `Jetson2Motion` 节点时钟，与相机的 ROS 时钟域一致。
Humble `rosidl` 无法可靠处理本仓库中文绝对路径；构建/测试应把 `rkros_ws/src`
按原样复制到 WSL 内纯 ASCII 工作目录，并设置 `PYTHONNOUSERSITE=1`，源码仍以本目录为准。
