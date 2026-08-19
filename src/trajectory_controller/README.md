# trajectory_controller

20~50Hz 定时运行，把 RobotTrack 的 8 点局部轨迹转换为 `cmd_vel_raw`。

当前实现采用连续折线 lookahead 跟踪，并加入推理延迟补偿：

## 输入

- `/leg_odom2`：`nav_msgs/msg/Odometry`
- `/robottrack/trajectory`：`robottrack_interfaces/msg/Trajectory`

## 输出

- `/robottrack/cmd_vel_raw`：`geometry_msgs/msg/Twist`
- `/robottrack/debug_path`：`nav_msgs/msg/Path`

## 控制逻辑

1. 收到轨迹时，用 `header.stamp`（图像时间）在 odom buffer 中查询参考位姿。
2. 控制循环把当前 odom 转到图像时刻车体系，等价于自动补偿“图像到推理完成”的位移。
3. 把当前位置投影到 8 点组成的连续折线，保持弧长进度只增不减。
4. 在 `progress + lookahead` 对应的线段内部插值得到连续目标点，计算方向误差和 yaw-rate 命令。
5. 做 yaw-rate 限幅、速度逼近、终点减速、超时停车和 EMA 平滑。

## 安全门禁

- 轨迹必须使用 `base_link`、`dt=0.1`，P0 必须为原点，所有点必须为有限值。
- 图像、结果和当前时间必须满足 `image_stamp <= result_stamp <= now`，过期结果直接拒绝。
- 同一指令版本的 `sequence_id` 必须递增，指令版本和结果时间不能回退。
- odom 必须为有限值且时间戳严格递增；图像时刻必须位于真实 odom buffer 范围内，不做首尾夹取。
- odom 默认超过 `0.20s` 即停车；第一阶段限速为 `vx <= 0.10m/s`、`|wz| <= 0.20rad/s`。
- 前视距离默认从 `0.10m` 随速度增加，最大 `0.20m`；这些数值仍需实机标定。

轨迹与 odom 门禁位于无 ROS 依赖的 `controller_safety` C++17 核心，可单独运行严格警告和 Sanitizer 测试。

## 运行

```bash
ros2 launch trajectory_controller path_follower.launch.py
```

参数见 `config/path_follower.yaml`。

## 注意

- `x/y` 单位、`yaw` 单位、点间距语义必须与模型输出契约一致。
- `/leg_odom2` 的时间戳必须和轨迹 `header.stamp` 使用同一时钟源。
- 当前工作区的 `Jetson2Motion.cpp` 与 `rkros_vcam` 均用各自 ROS 2 节点的 `now()` 生成时间戳；实机闭环前仍须确认所有节点的 `use_sim_time` 和系统时钟配置一致，否则控制器会按安全设计拒绝补偿。
- 轨迹仍按相邻预测点构成折线，不做样条拟合；连续性来自线段投影和弧长插值。
- 最终 `/cmd_vel` 由 `command_supervisor` 发布，本节点只发布未仲裁的 `cmd_vel_raw`。
