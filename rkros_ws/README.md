# rkros_ws

机器狗 VLA 的 ROS 2 / RKROS 构建工作空间。

## 构建（Ubuntu 端）

```bash
# 1. source RKROS / ROS 2 Humble underlay
source /opt/ros/humble/setup.bash
# 2. 安装缺失依赖后构建
cd rkros_ws
rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
source install/setup.bash
```

## 包划分

| 包 | 职责 |
|---|---|
| robottrack_interfaces | 轨迹 / 指令 / 状态等自定义消息与服务 |
| robottrack_runtime | 常驻 RKNN 推理 + Instruction Manager |
| trajectory_controller | 低频轨迹 -> 20~50Hz cmd_vel_raw |
| command_supervisor | 安全仲裁与唯一 /cmd_vel 出口 |
| robottrack_bringup | launch 与参数配置 |

细节见 `docs/MiniCPM_RobotTrack_RKROS部署方案.md`。
