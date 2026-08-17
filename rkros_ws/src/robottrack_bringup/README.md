# robottrack_bringup

部署参数和安全启动组合的唯一入口。

- `safe_control.launch.py`：只启动 trajectory controller 和 command supervisor，用于直接注入合成轨迹。
- `mock_vla.launch.py`：增加 `robottrack_runtime` Mock 后端，验证 image/instruction → trajectory → controller → supervisor → `/cmd_vel` 全链路。
- `hardware_vla.launch.py`：组合现有 `rkros_vcam` RTSP 输入、真实 RKNN Runtime、controller 和 supervisor；监督器仍以 disabled/unsafe 启动。

两种启动都不会启动 `rkros_dog_node`、`ActionRobot`、`jetson2motion` 或运动主机，因此主机测试不会驱动实机，也不会引入竞争的 `/cmd_vel` 发布者。

监督器启动时默认 disabled 且 `robot_safe=false`。任何非零自动速度通过前，必须先发布安全状态并显式调用 `/robottrack/enable`。手柄非中位、unsafe 或急停都会关闭自动控制；恢复必须重新显式 enable。

`mock_vla.launch.py` 只用于无硬件开发。真实部署必须将 Runtime 配置切换到已验证的 RKNN Engine，并依次完成 Golden、目标板长稳、悬空保护和低速开放场地验收。

板端首次启动示例：

```bash
ros2 launch robottrack_bringup hardware_vla.launch.py \
  rtsp_url:="rtsp://192.168.1.120:8554/test" \
  model_dir:=/opt/robottrack/model/rk1828 \
  policy_dir:=/opt/robottrack/model/policy
```

`rkros_vcam` 是 RKROS underlay 的运行依赖，本仓库不修改它。Runtime 接收其任意正尺寸
`rgb8`/`bgr8` 图像，并用与离线 Golden 一致的 bicubic 规则直接缩放到 384×384 RGB。
