# robottrack_interfaces

定义机器狗 VLA 的自定义 ROS 消息与服务：

- `Trajectory`：Header、dt、8 点 Pose2D、inference_ms、sequence_id、instruction_version
- `Instruction`：文本、版本、来源、时间戳
- `RobotTrackStatus`：模型/指令/控制/异常状态
- `Enable`、`EmergencyStop` 等 Service

详见部署方案 §9。
