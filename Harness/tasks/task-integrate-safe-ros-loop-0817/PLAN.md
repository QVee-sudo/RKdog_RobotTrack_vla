# task-integrate-safe-ros-loop-0817 - PLAN

## Goal

落实用户确认的 V0 lookahead + odom 基线、遥控优先安全边界、统一 Lite3
时间戳、ROS2 构建环境和 supervisor ROS 合成闭环。

## Scope

Write set:

- `rkros_ws/src/command_supervisor/**`
- `rkros_ws/src/robottrack_bringup/**`
- `rkros_ws/src/trajectory_controller/**`（只做已确认基线和集成）
- `rkros_ws/src/robottrack_runtime/**`（Runtime-owned 重构入口）
- `rkros_ws/README.md`
- `Harness/project/**`、`Harness/research/**` 与当前任务胶囊
- 已授权的外部时钟修复：
  `D:\project\rkros_check\rkros_demos\rkros_dog_demo\Lite3_ROS\src\transfer\src\Jetson2Motion.cpp`

Read-only reference:

- `D:\project\v1.0.5b10\rknn3-model-zoo\examples\MiniCPM_RobotTrack/**`

Forbidden:

- 不修改 model-zoo example；必要代码在 VLA 工作空间复制、保留许可与来源后重构。
- 不删除或覆盖 rkros_demos 及 model-zoo 的既有脏改动。
- 不让 VLA 自动切换运动主机到导航模式。
- 不削弱手柄/App 手动模式和急停；手柄活动必须使 VLA 自动输出失效并要求显式重启。
- 不声称未执行的板端/实机验证通过。

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | V0 控制器正式采用 lookahead + image-time odom compensation | 用户确认；推理延迟约 300ms，补偿是首闭环要求 | 2026-08-17 |
| 2 | model-zoo 保持只读 Golden 参考，生产 Engine 在 VLA workspace 内复制重构 | 用户明确指出 example 只是示例，VLA 应拥有生产实现 | 2026-08-17 |
| 3 | `Jetson2Motion` 所有 ROS 消息时间戳改用 node clock `now()` | 与相机节点统一 ROS clock domain | 2026-08-17 |
| 4 | 物理手柄/App 仍由运动主机手动模式直接控制；supervisor 不回灌 `/handle_state` | 避免重复命令，保留原生人工控制链 | 2026-08-17 |
| 5 | `/handle_state` 任一轴超 deadband 立即 disable VLA，回零后也必须显式 re-enable | 防止从手动切回自动时旧自治命令立即恢复 | 2026-08-17 |
| 6 | Supervisor API：SetBool enable、Bool robot_safe、Bool estop(true-only latch)、Trigger reset；默认 disabled/unsafe | 标准 ROS 类型、fail closed，避免未必要的自定义控制服务 | 2026-08-17 |
| 7 | supervisor 是唯一 VLA `/cmd_vel` publisher；`rkros_dog_node` 不得同时启动或须 remap | 消除竞争发布者 | 2026-08-17 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-001 | 遥控器/APP 手动链路、ROS 自动链和竞争发布者有源码证据 | Lite3 README/Jetson2Motion/ActionRobot/rkros_dog audit | complete |
| AC-002 | Runtime 方案明确为 VLA-owned copy/refactor，model-zoo 不被修改 | architecture/runtime plan + external git status | complete |
| AC-003 | `/leg_odom2` 与 camera 使用相同 ROS node clock | source diff + Lite3 transfer build | complete |
| AC-004 | interfaces/controller/supervisor 在 Humble `colcon build/test` 通过 | ASCII staging colcon build/test: 4 packages, 15 tests | complete |
| AC-005 | supervisor 连续输出、watchdog、estop/reset、robot-safe 和 handle takeover 经 ROS 测试 | `test_command_supervisor_node.py` | complete |
| AC-006 | 合成 trajectory/odom -> controller -> supervisor 闭环在无运动主机下验证 | `test_safe_control_loop.py` | complete |
| AC-007 | V0 控制策略和人工接管规则写入架构/PRD/bringup | docs/config/launch validation | complete |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| 运动主机没有公开手动/自动 mode topic | 手柄活动直接 disable VLA；切回自动仍要求显式 enable | open |
| `/robot_state` 数值未有完整安全状态表 | V0 使用显式 `/robottrack/robot_safe`，默认 false；上板前再绑定正式状态映射 | open |
| WSL ROS apt/network 状态未知 | Humble ros-base、ros-dev-tools、colcon 已按官方 Jammy 流程安装 | resolved |
| rkros_demos 是已有脏 worktree | 只修改已授权文件；path-scoped diff 和 transfer build 通过，生成物已清理 | mitigated |
| 目标板与模型资产不在本机 | 合成 ROS 闭环先验收，板端 Golden/实机保持后续 gate | open |
