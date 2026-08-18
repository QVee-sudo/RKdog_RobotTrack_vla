# Lite3 视觉 VLA 仿真环境搭建手册

> 适用目标：在暂时没有 Lite3 实机时，用 Ubuntu 22.04、ROS 2 Humble 和 Gazebo Classic 建立“机械狗运动 + 前视摄像头 + 里程计 + 当前 VLA 控制链”的可重复仿真环境。
>
> 文档快照：2026-08-17。首次成功搭建后，必须记录并锁定所有仓库 commit；不要长期跟随 `main`。

## 1. 先读结论

短期主线采用：

- **机械狗运动底座**：[`fan-ziqi/rl_sar`](https://github.com/fan-ziqi/rl_sar) 的 `v3.2.0`，ROS 2 Humble + Gazebo Classic，使用 `rname:=lite3`。
- **Lite3 几何参考**：[`DeepRoboticsLab/deep_robotics_model`](https://github.com/DeepRoboticsLab/deep_robotics_model)；只作为官方 URDF/MJCF/USD 尺寸和坐标参考，不直接替换 `rl_sar` 的可运动模型。
- **视觉传感器**：Gazebo `libgazebo_ros_camera.so`，初始直接发布 ROS 2 `sensor_msgs/msg/Image`，不先引入 RTSP。
- **VLA 上位控制**：本项目现有 `robottrack_runtime`、`trajectory_controller`、`command_supervisor`。
- **底盘接口**：VLA 最终输出 `/cmd_vel`，由 `rl_sar` 导航模式消费。
- **定位接口**：新增一个仿真适配节点，把 Gazebo 中 Lite3 的机身位姿和速度转换为现有控制器要求的 `/leg_odom2`。

本仓库现已包含 `robottrack_sim` 仿真适配包、带摄像头的 Lite3 派生描述、走廊世界和仿真总启动文件。当前 Windows 维护机只完成源码整理与静态合同测试，没有安装 ROS/Gazebo，也没有执行 G0～G5；首次动态构建和运行仍须在 Linux 开发机逐门验收。

Gazebo Classic 已结束官方维护，所以这里把它作为快速验证当前 ROS 2 Humble/Lite3 代码的过渡方案。长期如果仿真成为主开发平台，再迁移到 ROS 2 Humble 官方配对的 Gazebo Fortress/`ros_gz`；不要在第一次闭环前同时做仿真器迁移。

## 2. 最终数据流

```text
Gazebo Classic
  ├─ Lite3 + rl_sar RL 步态控制
  ├─ 前视相机 ───────────────> /rkros/vcam/image_raw
  └─ 机身真值位姿/速度
               │
               v
     robottrack_sim 里程计适配 ─> /leg_odom2

/robottrack/instruction
          │
          v
robottrack_runtime (先 mock，后 RKNN 板端)
          │ /robottrack/trajectory
          v
trajectory_controller
          │ /robottrack/cmd_vel_raw
          v
command_supervisor
          │ /cmd_vel
          v
rl_sar navigation mode ───────> Lite3 关节控制
```

这里暂时不引入 Nav2。当前 VLA 已经生成局部轨迹，`trajectory_controller` 负责沿轨迹连续选取前视点并输出速度；Nav2 只有在以后需要全局地图、全局规划、避障恢复或任务级导航时才加入。

## 3. 分阶段验收原则

每一阶段通过后再继续下一阶段：

| 阶段 | 内容 | 通过条件 |
|---|---|---|
| G0 | Linux/ROS/Gazebo 基础环境 | ROS 2 Humble、Gazebo 11 正常启动 |
| G1 | Lite3 基础仿真 | 机器人站稳，可通过 `/cmd_vel` 前进和转向 |
| G2 | 前视摄像头 | 图像话题持续、时间戳递增、画面随机器人运动 |
| G3 | 仿真里程计 | `/leg_odom2` ≥ 20 Hz，坐标和速度方向正确 |
| G4 | 主机 mock VLA 闭环 | 指令→轨迹→安全监督→`/cmd_vel` 全链路闭合 |
| G5 | RK 板端真实五模型 | Gazebo 图像送入开发板，RKNN 轨迹控制闭环 |
| G6 | 可选 RTSP/复杂场景 | RTSP 与 ROS 直连结果一致，楼梯/室内场景可重复 |

如果某一门失败，先解决该门，不要绕过安全监督直接跑后续闭环。

## 4. 推荐开发机

- Ubuntu 22.04 原生系统，x86_64。
- ROS 2 Humble Desktop。
- 16 GB 内存起步，建议 32 GB。
- 至少 30 GB 可用磁盘。
- 独立显卡不是必需；Gazebo GUI 需要可用的 OpenGL。
- 优先原生 Ubuntu。WSL2/虚拟机可以做编译，但 GUI、DDS、多机网络和显卡问题会增加排障成本。

本文约定目录：

```bash
~/RKdog_RobotTrack_vla       # 本项目；与 GitHub 仓库名一致
~/sim_ws/rl_sar              # 第三方机械狗仿真，独立维护
~/sim_assets                 # 官方模型和场景资源
```

不要把第三方 `rl_sar` 源码复制进本项目，也不要为了加摄像头直接修改它。派生描述、桥接节点和总启动文件已经放在本项目的 `robottrack_sim` 包中；外部版本由 `third_party.repos` 固定。

## 5. G0：安装 Ubuntu、ROS 2 和 Gazebo

### 5.1 安装 ROS 2 Humble

按照 ROS 官方的 Ubuntu deb 安装说明完成 ROS 2 Humble Desktop：

- <https://docs.ros.org/en/humble/Installation/Ubuntu-Install-Debs.html>

安装后执行：

```bash
source /opt/ros/humble/setup.bash
echo "source /opt/ros/humble/setup.bash" >> ~/.bashrc
printenv ROS_DISTRO
```

预期输出：

```text
humble
```

### 5.2 安装通用构建工具

```bash
sudo apt update
sudo apt install -y \
  git git-lfs cmake g++ build-essential \
  python3-colcon-common-extensions python3-rosdep python3-vcstool \
  libyaml-cpp-dev libeigen3-dev libboost-all-dev \
  libspdlog-dev libfmt-dev libtbb-dev liblcm-dev

sudo rosdep init 2>/dev/null || true
rosdep update
git lfs install
```

### 5.3 安装 `rl_sar` 的 ROS 2 依赖

```bash
sudo apt install -y \
  ros-humble-teleop-twist-keyboard \
  ros-humble-ros2-control \
  ros-humble-ros2-controllers \
  ros-humble-control-toolbox \
  ros-humble-robot-state-publisher \
  ros-humble-joint-state-publisher-gui \
  ros-humble-gazebo-ros2-control \
  ros-humble-gazebo-ros-pkgs \
  ros-humble-xacro \
  ros-humble-cv-bridge \
  ros-humble-image-transport \
  ros-humble-rqt-image-view
```

验证：

```bash
gazebo --version
ros2 pkg prefix gazebo_ros
ros2 pkg prefix gazebo_ros2_control
```

预期 Gazebo 主版本为 11，并且两个 `ros2 pkg prefix` 都能返回路径。

## 6. G1：拉取并运行 Lite3 基础仿真

### 6.1 拉取已确认含 Lite3 仿真的版本

`v3.2.0` 中可以确认存在 Lite3 描述、`lite3/himloco` 配置以及 ROS 2 Gazebo 启动文件。先用这个版本建立基线，不直接使用变化中的 `main`。

```bash
mkdir -p ~/sim_ws
vcs import ~/sim_ws \
  < ~/RKdog_RobotTrack_vla/rkros_ws/src/robottrack_sim/third_party.repos
cd ~/sim_ws/rl_sar
git submodule update --init --recursive --recommend-shallow --progress
git rev-parse HEAD | tee RL_SAR_COMMIT.txt
test "$(git rev-parse HEAD)" = "766d97cc1cc9e5fa6c3873d6fc249d8f71860e35"
```

确认关键文件存在：

```bash
test -f src/robots/lite3_description/xacro/robot.xacro
test -f src/rl_sar/policy/lite3/base.yaml
test -f src/rl_sar/policy/lite3/himloco/config.yaml
```

如果任何一条失败，停止，不要换成 `main` 碰运气；先检查 tag、子模块和上游目录结构。

### 6.2 确认步态模型文件

```bash
grep -n "model_name" src/rl_sar/policy/lite3/himloco/config.yaml
find src/rl_sar/policy/lite3/himloco -maxdepth 1 \
  \( -name '*.pt' -o -name '*.onnx' \) -print
```

配置文件应指向实际存在的策略文件。若模型不存在或 Git LFS 只拉到了指针：

```bash
git lfs pull
git submodule update --init --recursive
```

仍然缺失时，先按 `rl_sar` 对应版本 README 获取策略文件，不要用其他机器人的策略替代 Lite3。

### 6.3 构建

```bash
cd ~/sim_ws/rl_sar
source /opt/ros/humble/setup.bash
./build.sh
```

构建后验证：

```bash
source ~/sim_ws/rl_sar/install/setup.bash
ros2 pkg prefix lite3_description
ros2 pkg prefix rl_sar
ros2 pkg executables rl_sar | grep rl_sim
```

### 6.4 启动 Lite3

终端 A：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash
ros2 launch rl_sar gazebo.launch.py rname:=lite3
```

终端 B：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash
ros2 run rl_sar rl_sim
```

`rl_sim` 必须运行，否则没有步态控制，机器人可能直接倒下。Gazebo 中机器人看不到或站立失败时，在 `rl_sim` 终端按 `R` 重置。

### 6.5 验证 `/cmd_vel`

在 `rl_sim` 终端按 `N` 切换到 navigation mode。然后在终端 C 发送低速指令：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash

ros2 topic pub -r 10 /cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 0.05}, angular: {z: 0.0}}"
```

按 `Ctrl+C` 停止后，显式发送零速度：

```bash
ros2 topic pub --once /cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 0.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: 0.0}}"
```

再分别测试 `angular.z: 0.10` 和 `angular.z: -0.10`。只有前进、左右转方向都正确，G1 才通过。

## 7. 获取官方 Lite3 模型作为参考

这一步不参与 `rl_sar` 的基础运行，只为后续核对摄像头安装位置、机身尺寸和坐标系。

```bash
mkdir -p ~/sim_assets
cd ~/sim_assets
git clone https://github.com/DeepRoboticsLab/deep_robotics_model.git
cd deep_robotics_model
git rev-parse HEAD | tee DEEP_ROBOTICS_MODEL_COMMIT.txt
test -d Lite3
```

不要直接用官方纯 URDF 覆盖 `rl_sar` 的模型。可运动仿真还包含关节控制器、Gazebo 参数和 RL 策略配置，单纯替换 URDF 容易造成关节名、惯量或控制器不匹配。

## 8. G2：加入前视摄像头

### 8.1 实现位置

本仓库已经包含：

```text
rkros_ws/src/robottrack_sim/
├── package.xml
├── setup.py / setup.cfg
├── launch/lite3_vla_sim.launch.py
├── urdf/lite3_vla.urdf.xacro
├── urdf/front_camera.gazebo.xacro
├── config/sim.yaml
├── robottrack_sim/odom_reframer.py
├── third_party.repos
└── worlds/robottrack_corridor.world
```

`lite3_vla.urdf.xacro` 应引用/派生 `lite3_description`，然后在 Lite3 的 `TORSO` 上添加相机，而不是修改 `~/sim_ws/rl_sar`。

### 8.2 建议的摄像头参数

第一版只做单目 RGB：

| 参数 | 初值 |
|---|---:|
| 安装父链接 | `TORSO` |
| 相对位置 | `x=0.23, y=0.0, z=0.08 m` |
| 分辨率 | `640 × 480` |
| 帧率 | `10 Hz` |
| 水平视场角 | `1.3962634 rad`（约 80°） |
| 近裁剪 | `0.02 m` |
| 远裁剪 | `30 m` |
| 期望图像话题 | `/rkros/vcam/image_raw` |
| 期望相机信息 | `/rkros/vcam/camera_info` |
| 图像 frame | `camera_optical_frame` |

现有模型推理输入最终会缩放，不需要一开始就使用 1080p。10 Hz 更接近当前相机配置，也能降低 DDS 带宽和 Gazebo 渲染开销。

### 8.3 Gazebo Classic 插件骨架

下面是待加入 `front_camera.gazebo.xacro` 的核心内容；包实现时还要补齐 `camera_link`、`camera_optical_frame` 和固定关节：

```xml
<gazebo reference="camera_link">
  <sensor name="front_camera" type="camera">
    <always_on>true</always_on>
    <visualize>true</visualize>
    <update_rate>10.0</update_rate>
    <camera name="front">
      <horizontal_fov>1.3962634</horizontal_fov>
      <image>
        <width>640</width>
        <height>480</height>
        <format>R8G8B8</format>
      </image>
      <clip>
        <near>0.02</near>
        <far>30.0</far>
      </clip>
      <noise>
        <type>gaussian</type>
        <mean>0.0</mean>
        <stddev>0.007</stddev>
      </noise>
    </camera>
    <plugin name="front_camera_controller" filename="libgazebo_ros_camera.so">
      <ros>
        <namespace>/rkros/vcam</namespace>
        <remapping>image_raw:=image_raw</remapping>
        <remapping>camera_info:=camera_info</remapping>
      </ros>
      <frame_name>camera_optical_frame</frame_name>
    </plugin>
  </sensor>
</gazebo>
```

插件在不同 `gazebo_ros_pkgs` 版本中的命名/重映射行为可能有差异，所以**以运行时发现的话题为准**，不要只看 Xacro 判断成功。

### 8.4 验收摄像头

```bash
ros2 topic list | sort | grep -E 'image|camera'
ros2 topic info -v /rkros/vcam/image_raw
ros2 topic hz /rkros/vcam/image_raw
ros2 topic echo --once /rkros/vcam/camera_info
rqt_image_view /rkros/vcam/image_raw
```

G2 通过条件：

- 图像约 10 Hz，不形成长时间中断。
- `header.stamp` 随仿真时间递增。
- 机器人前进、转向时画面方向正确。
- 画面不是机身内部、地面或完全反向。
- `robottrack_runtime` 订阅和相机发布的 QoS 兼容。

如果插件实际发布了其他话题，优先在总启动文件中重映射到 `/rkros/vcam/image_raw`；临时也可以覆盖运行时参数 `image_topic`，但最终项目接口应保持统一。

## 9. G3：提供 `/leg_odom2`

当前 `trajectory_controller` 默认只接受：

```text
topic: /leg_odom2
type:  nav_msgs/msg/Odometry
freshness: 0.20 s 内
```

因此 `robottrack_sim` 需要增加里程计适配节点。数据源可选择 Gazebo P3D 插件、实体状态服务或等价真值接口；选型以目标 `rl_sar/Gazebo` 版本实际可用接口为准，但输出合同固定为：

- 发布 `/leg_odom2`，类型 `nav_msgs/msg/Odometry`。
- `header.frame_id = "odom"`。
- `child_frame_id = "base_link"`；如果仿真模型仍使用 `TORSO`，适配节点负责统一语义，不让上层依赖第三方链接名。
- 位姿是启动时建立的局部 `odom` 坐标，不要每帧重置原点。
- `twist` 与位姿坐标约定一致，所有值有限。
- 发布频率至少 20 Hz，推荐 50 Hz。
- 使用 `/clock`，所有节点统一 `use_sim_time:=true`。

验收：

```bash
ros2 topic hz /leg_odom2
ros2 topic echo --once /leg_odom2
```

当前适配器发布的是 `Odometry` 合同，不额外广播 `odom -> base_link` TF，避免和上游
Lite3 的 `TORSO` 链接命名产生双父级冲突；现有轨迹控制器直接消费 `/leg_odom2`。

人工检查：

- 机器人向前走，局部 `x` 应增加。
- 原地左转，yaw 应按 ROS 右手系增加。
- 停止时线速度、角速度应回到零附近。
- Gazebo 暂停时，控制链应因数据过期输出零速度，而不是继续运动。

不要同时启用两个里程计发布者，也不要用静态 TF 冒充动态里程计。

## 10. 构建本项目 VLA 工作空间

从项目 GitHub 仓库拉取：

```bash
cd ~
git clone https://github.com/QVee-sudo/RKdog_RobotTrack_vla.git
cd ~/RKdog_RobotTrack_vla/rkros_ws
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash

rosdep install --from-paths src --ignore-src -r -y \
  --skip-keys "rl_sar lite3_description"
colcon build --symlink-install
source install/setup.bash
```

验证当前已有包：

```bash
ros2 pkg prefix robottrack_interfaces
ros2 pkg prefix robottrack_runtime
ros2 pkg prefix trajectory_controller
ros2 pkg prefix command_supervisor
ros2 pkg prefix robottrack_bringup
ros2 pkg prefix robottrack_sim
ros2 launch robottrack_sim lite3_vla_sim.launch.py --show-args
```

### 10.1 运行项目测试

```bash
cd ~/RKdog_RobotTrack_vla/rkros_ws
source /opt/ros/humble/setup.bash
colcon test --event-handlers console_direct+
colcon test-result --verbose
```

必须先保证测试无失败，再做闭环运动。

## 11. G4：主机 mock VLA 闭环

这是第一条完整闭环，但不运行 RKNN。`lite3_vla_sim.launch.py` 已统一向项目节点传入 `use_sim_time`，并可用 `runtime_backend:=mock` 启动 VLA 控制链。以下命令是 Linux 开发机的预期动态验收入口，尚未在当前 Windows 维护机运行。

### 11.1 启动顺序

1. Gazebo + Lite3 派生模型 + 相机 + 里程计适配。
2. `ros2 run rl_sar rl_sim`，按 `N` 进入 navigation mode。
3. 启动本项目 mock runtime 和安全控制。
4. 发布自然语言指令。
5. 确认各级话题后，最后才允许 `command_supervisor` 输出非零速度。

先启动总仿真：

```bash
source /opt/ros/humble/setup.bash
source ~/sim_ws/rl_sar/install/setup.bash
source ~/RKdog_RobotTrack_vla/rkros_ws/install/setup.bash
ros2 launch robottrack_sim lite3_vla_sim.launch.py \
  runtime_backend:=mock
```

随后在另一个交互终端运行 `ros2 run rl_sar rl_sim`，按 `N` 进入 navigation mode。`rl_sim` 需要读取键盘，所以没有被塞进总启动文件。总启动已包含 Gazebo、Lite3 派生模型、Mock runtime、安全控制节点和里程计适配，并向这些项目节点显式传入仿真时钟。

### 11.2 发布指令

```bash
source ~/RKdog_RobotTrack_vla/rkros_ws/install/setup.bash
ros2 topic pub --once /robottrack/instruction \
  robottrack_interfaces/msg/Instruction \
  "{version: 1, text: '沿着前方通道向前走'}"
```

每次修改文本都增加 `version`，不要重复使用旧版本号。

### 11.3 先观察，不授权运动

```bash
ros2 topic hz /rkros/vcam/image_raw
ros2 topic hz /leg_odom2
ros2 topic echo --once /robottrack/runtime_status
ros2 topic echo --once /robottrack/trajectory
ros2 topic echo /robottrack/cmd_vel_raw
ros2 topic echo /cmd_vel
```

此时 `/cmd_vel` 应保持零，因为监督器启动时默认是 disabled 且 unsafe。

### 11.4 安全授权

确认画面、轨迹、里程计和原始速度都正常后，先保持遥控输入中立，再执行：

```bash
ros2 topic pub --once /robottrack/robot_safe \
  std_msgs/msg/Bool "{data: true}"

ros2 service call /robottrack/enable \
  std_srvs/srv/SetBool "{data: true}"
```

监督器最终输出限幅为当前配置：

```text
linear.x ≤ 0.10 m/s
linear.y = 0
|angular.z| ≤ 0.20 rad/s
```

紧急停止：

```bash
ros2 topic pub --once /robottrack/emergency_stop \
  std_msgs/msg/Bool "{data: true}"
```

复位前必须先确认安全条件，复位后仍然需要重新 enable：

```bash
ros2 topic pub --once /robottrack/robot_safe \
  std_msgs/msg/Bool "{data: true}"
ros2 service call /robottrack/reset_emergency_stop \
  std_srvs/srv/Trigger "{}"
ros2 service call /robottrack/enable \
  std_srvs/srv/SetBool "{data: true}"
```

G4 通过条件：

- 相机图像触发 mock 推理并发布轨迹。
- `/robottrack/trajectory` 的 `frame_id` 和时间戳被控制器接受。
- `/leg_odom2` 新鲜时控制器输出，超过 0.20 s 时自动停止。
- 轨迹超过 0.50 s 未更新时自动停止。
- 未发布 `robot_safe` 或未 enable 时 `/cmd_vel` 始终为零。
- 急停可锁存，且复位后不会自动恢复运动。

## 12. G5：RK 开发板参与真实五模型推理

不要在 x86 开发机上启动 `hardware_vla.launch.py`：它包含 `rkros_vcam` 和 RKNN 后端，目标是 Rockchip 板端环境。

推荐分两步：

### 12.1 首选：ROS 2 DDS 直传图像

开发机运行 Gazebo、相机、里程计和步态；RK 板运行 `robottrack_runtime` 的 RKNN 后端。两台机器：

- 处于同一局域网。
- `ROS_DOMAIN_ID` 相同。
- DDS 实现和网络接口配置一致。
- 使用 chrony/NTP 对时，因为当前程序会检查消息新鲜度和未来时间戳。
- 先用有线网络；640×480 RGB、10 Hz 的原始图像约为 9 MB/s 量级。

两端示例：

```bash
export ROS_DOMAIN_ID=37
```

在板端先确认能看到开发机话题：

```bash
ros2 topic list | grep rkros
ros2 topic hz /rkros/vcam/image_raw
ros2 topic echo --once /clock
```

### 12.2 后续：RTSP 回环

只有 DDS 直传闭环通过后，再验证“Gazebo 图像 → 编码/RTSP → `rkros_vcam` → `/rkros/vcam/image_raw`”。这样一旦失败，可以明确是 RTSP 链路而不是相机插件、VLA 或控制器的问题。

RTSP 测试必须另外记录：

- 编码器、分辨率、帧率、码率和关键帧间隔。
- 端到端延迟和抖动。
- 断流后的重连行为。
- 重连期间是否持续输出零速度。

板端硬件启动示意：

```bash
ros2 launch robottrack_bringup hardware_vla.launch.py \
  rtsp_url:="rtsp://<SIM_HOST>:8554/lite3" \
  model_dir:=/opt/robottrack/model/rk1828 \
  policy_dir:=/opt/robottrack/model/policy \
  camera_fps:=10.0
```

上面只有在板端已经安装 `rkros_vcam`、RKNN 运行库、五个模型及 policy 资产后才能执行。

## 13. 场景安排

按难度逐步增加，不要一开始就使用复杂室内环境：

1. 空旷平地：验证方向、速度、急停。
2. `rl_sar` 自带 stairs world：验证抖动、俯仰和视觉变化；不要求当前局部控制器自动爬楼。
3. 简单走廊：直行、弯道和岔路。
4. 稀疏静态障碍：验证 VLA 对视觉变化的响应。
5. 光照、纹理和相机噪声变化。

可参考：

- [TurtleBot3 simulations](https://github.com/ROBOTIS-GIT/turtlebot3_simulations) 的 ROS 2 世界和组织方式。
- AWS RoboMaker small house/bookstore/warehouse 世界可作为资产来源，但相关仓库已归档，只应固定 commit 后 vendor 使用，不作为在线依赖。

导入外部 world 时必须检查模型许可证、纹理路径和 Gazebo Classic 兼容性。

## 14. 常见故障

### 14.1 Lite3 一启动就倒

- 检查 `rl_sim` 是否在第二终端运行。
- 在 `rl_sim` 终端按 `R` 重置。
- 检查 Lite3 策略文件是否真实存在，而不是 Git LFS 指针。
- 不要先改关节名、惯量、控制周期或 policy 配置。

### 14.2 机器人不响应 `/cmd_vel`

```bash
ros2 topic info -v /cmd_vel
```

- 在 `rl_sim` 终端按 `N` 进入 navigation mode。
- 确认 `/cmd_vel` 只有预期发布者。
- 先用手工低速话题排除 VLA。
- 检查 `rl_sim` 终端是否报告 FSM 或 policy 错误。

### 14.3 相机无图像

```bash
ros2 topic list | grep -E 'image|camera'
ldconfig -p | grep libgazebo_ros_camera
ros2 topic info -v /rkros/vcam/image_raw
```

- 确认安装 `ros-humble-gazebo-ros-pkgs`。
- 确认 sensor 的 reference link 存在。
- 检查实际话题名和 QoS。
- 先用 `rqt_image_view`，不要先接 RTSP。

### 14.4 有轨迹但无控制输出

- `/leg_odom2` 是否存在且小于 0.20 s。
- 轨迹是否小于 0.50 s。
- 所有节点是否使用相同的仿真时钟。
- `robot_safe`、enable、急停锁存状态是否正确。
- 遥控器 `/handle_state` 是否在 deadband 内；监督器要求中立手柄才能授权自动控制。

### 14.5 Gazebo 卡顿或黑屏

```bash
glxinfo -B
echo $DISPLAY
```

- 确认 OpenGL 驱动和显示环境正常。
- 先关闭相机 `visualize` 或降低帧率排查渲染负载。
- 远程机器优先使用本地显示或可靠的硬件加速远程桌面。

### 14.6 多机能发现节点但收不到图像

- 两端 `ROS_DOMAIN_ID` 必须相同。
- 检查防火墙和 DDS 网卡选择。
- 用小消息话题先验证 DDS，再测试大图像。
- 比较两端系统时间：`timedatectl status`、`chronyc tracking`。
- 必要时降低到 320×240、5 Hz 进行链路定位。

## 15. 每次成功搭建后保存证据

```bash
mkdir -p ~/sim_evidence

{
  date -Iseconds
  lsb_release -a
  uname -a
  printenv ROS_DISTRO
  gazebo --version
} | tee ~/sim_evidence/environment.txt

git -C ~/sim_ws/rl_sar rev-parse HEAD \
  | tee ~/sim_evidence/rl_sar_commit.txt

git -C ~/sim_assets/deep_robotics_model rev-parse HEAD \
  | tee ~/sim_evidence/deep_robotics_model_commit.txt

git -C ~/RKdog_RobotTrack_vla rev-parse HEAD \
  | tee ~/sim_evidence/rkros_check_commit.txt

ros2 topic list | sort | tee ~/sim_evidence/topics.txt
ros2 node list | sort | tee ~/sim_evidence/nodes.txt
```

建议再录一个 rosbag：

```bash
ros2 bag record \
  /clock \
  /rkros/vcam/image_raw \
  /rkros/vcam/camera_info \
  /leg_odom2 \
  /robottrack/instruction \
  /robottrack/trajectory \
  /robottrack/cmd_vel_raw \
  /cmd_vel
```

## 16. 首次 Linux 搭建检查表

- [ ] Ubuntu 22.04 原生系统。
- [ ] ROS 2 Humble 和 Gazebo 11 可用。
- [ ] `rl_sar v3.2.0` 及子模块完整。
- [ ] Lite3 policy 文件不是 LFS 指针。
- [ ] Lite3 能站稳并响应手工 `/cmd_vel`。
- [ ] 官方 Lite3 模型 commit 已记录。
- [ ] `robottrack_sim` 已实现并通过构建测试。
- [ ] `/rkros/vcam/image_raw` 稳定约 10 Hz。
- [ ] `/leg_odom2` 稳定至少 20 Hz，方向正确。
- [ ] 所有仿真节点 `use_sim_time=true`。
- [ ] mock VLA 可发布轨迹。
- [ ] 监督器未授权时 `/cmd_vel` 为零。
- [ ] 安全授权后能低速闭环运动。
- [ ] 急停、数据超时、断图像均能停车。
- [ ] 最后才接 RKNN 开发板和 RTSP。

## 17. 上游资料

- `rl_sar`：<https://github.com/fan-ziqi/rl_sar>
- `rl_sar v3.2.0` 发布：<https://github.com/fan-ziqi/rl_sar/releases/tag/v3.2.0>
- DeepRobotics 官方模型：<https://github.com/DeepRoboticsLab/deep_robotics_model>
- DeepRobotics Lite3 RL 部署参考：<https://github.com/DeepRoboticsLab/Lite3_rl_deploy>
- Gazebo ROS 相机示例：<https://github.com/ros-simulation/gazebo_ros_pkgs/blob/ros2/gazebo_plugins/worlds/gazebo_ros_camera_demo.world>
- ROS 2 Humble 安装：<https://docs.ros.org/en/humble/Installation.html>
- Gazebo Classic 迁移说明：<https://github.com/gazebosim/docs/blob/master/migrating_gazebo_classic_ros2_packages.md>

## 18. Linux 开发机动态验收工作

仓库侧的 `robottrack_sim` 源码和静态合同已经准备好。Linux 开发机拉取后按顺序完成：

1. 用 `third_party.repos` 拉取并构建固定的 `rl_sar v3.2.0`。
2. source `rl_sar` underlay，构建本项目全部六个 ROS 2 包并运行 `colcon test`。
3. 单独验证 Xacro 展开、Gazebo 插件加载、相机话题和 `/leg_odom2` 频率/方向。
4. 以 `start_vla:=false` 完成 Lite3 站立及手工低速 `/cmd_vel` 测试。
5. 单独启动交互式 `rl_sim`，按 `N` 进入 navigation mode。
6. 以 `runtime_backend:=mock` 验证完整 VLA、安全授权、超时和急停闭环。
7. 保存版本、话题、节点、日志和 rosbag 证据，再决定是否进入板端 RKNN/RTSP 阶段。

以上动态门当前均标记为 **NOT RUN**，不能用 Windows 静态测试替代。
