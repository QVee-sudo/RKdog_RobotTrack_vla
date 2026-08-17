# robottrack_interfaces

机器狗 VLA 首版自定义 ROS 2 消息定义。

当前仅包含：

- `Trajectory`：`Header header`（图像采集时刻，`frame_id=base_link`）、`result_stamp`（推理完成时刻）、`dt=0.1 s`、`TrajectoryPoint[8] points`、`inference_sec`、`sequence_id`、`instruction_version`
- `TrajectoryPoint`：`x` / `y` 单位为米，`yaw` 单位为弧度；累计局部位姿，P0 为原点，`x` 前、`y` 左、左转为正

`Instruction`、`RobotTrackStatus`、`Enable` / `EmergencyStop` 等消息与服务按部署方案 §9 预留，后续版本补充。

详见部署方案 §9。
