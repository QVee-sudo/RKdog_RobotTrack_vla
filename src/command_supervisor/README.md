# command_supervisor

安全与控制权仲裁，未来作为唯一的自动 `/cmd_vel` 发布者。

## 当前实现

当前阶段实现与 ROS 传输解耦的 C++17 `SupervisorCore`，负责：

- 全局使能与机器人安全状态；
- 自动/人工控制源选择，人工优先；
- 急停锁存与显式复位；
- 接收时间看门狗；
- NaN/Inf 和未来时间戳拒绝；
- 最终速度限幅，首版默认 `vx=0.10 m/s`、`vy=0`、`wz=0.20 rad/s`；
- 所有不安全条件输出精确零速度和可观测停止原因。

ROS2 节点、话题和服务适配器留到下一任务，在外部 API 定稿后接入；本阶段核心不会发布 `/cmd_vel`。

## 无 ROS 环境的核心验证

```bash
g++ -std=c++17 -Wall -Wextra -Werror -pedantic \
  -Iinclude src/supervisor_core.cpp test/supervisor_core_test.cpp \
  -o /tmp/supervisor_core_test
/tmp/supervisor_core_test
```

## ROS2 / colcon 验证

```bash
colcon build --packages-select command_supervisor
colcon test --packages-select command_supervisor
colcon test-result --verbose
```
