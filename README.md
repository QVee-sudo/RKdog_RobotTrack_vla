# RKdog RobotTrack VLA ROS 2 Workspace

这是 RKdog RobotTrack VLA 的纯 ROS 2 工作空间分支。
本分支不包含 Harness、AI 工作流、模型资料或项目管理文件，适合作为用户直接 clone 的备用入口。

## 获取

```bash
git clone -b ros2-workspace \
  https://github.com/QVee-sudo/RKdog_RobotTrack_vla.git
cd RKdog_RobotTrack_vla
```

## 构建（Ubuntu 端）

```bash
# 1. source RKROS / ROS 2 Humble underlay
source /opt/ros/humble/setup.bash
# 2. 仿真包需要先构建并 source rl_sar v3.2.0 underlay
vcs import ~/sim_ws < src/robottrack_sim/third_party.repos
cd ~/sim_ws/rl_sar
./build.sh
source install/setup.bash

# 3. 安装缺失依赖后构建本工作空间
cd ~/RKdog_RobotTrack_vla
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

各功能包的边界和参数说明见对应 `src/*/README.md`。
Lite3 仿真分阶段搭建和动态验收见 `src/robottrack_sim/README.md`。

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
cd ~/RKdog_RobotTrack_vla
rosdep install --from-paths src --ignore-src -r -y \
  --skip-keys "rl_sar lite3_description"
colcon build --symlink-install --packages-select robottrack_interfaces trajectory_controller command_supervisor robottrack_bringup
source install/setup.bash
colcon test --packages-select robottrack_interfaces trajectory_controller command_supervisor robottrack_bringup
colcon test-result --verbose
ros2 launch robottrack_bringup safe_control.launch.py
```

## Lite3 仿真

先完成 `rl_sar v3.2.0` underlay 构建，再启动本分支的仿真覆盖包：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash
source ~/RKdog_RobotTrack_vla/install/setup.bash
ros2 launch robottrack_sim lite3_vla_sim.launch.py runtime_backend:=mock
```

另开终端运行 `ros2 run rl_sar rl_sim`，按 `N` 进入 navigation mode。
仿真源码可以在 Windows 维护机做静态检查，但 ROS 2 构建、Gazebo 插件和运动闭环必须在 Linux 开发机验收。

## 目录

```text
src/
├── robottrack_interfaces/
├── robottrack_runtime/
├── trajectory_controller/
├── command_supervisor/
├── robottrack_bringup/
└── robottrack_sim/
```

Lite3 `/leg_odom2` 已改用 `Jetson2Motion` 节点时钟，与相机的 ROS 时钟域一致。
Humble `rosidl` 无法可靠处理中文绝对路径；如果开发机路径包含中文，建议把本仓库复制到
WSL 内纯 ASCII 工作目录，并设置 `PYTHONNOUSERSITE=1`。
