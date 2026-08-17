# task-confirm-d0-output-contract-0813 - PLAN

## Goal

- Outcome: 确认 D0 模型输出契约，定稿并编译 `robottrack_interfaces`，使接口定义与确认契约一致。
- Non-goals: 不实现 `trajectory_controller` / Runtime / Supervisor 逻辑，不联机，不修改 ROS1 参考实现，不提前定义未确认的消息与服务。

## Scope

- Write set: `rkros_ws/src/robottrack_interfaces/**`；为完成联合构建基线，允许仅修改 `trajectory_controller/CMakeLists.txt` 与 `trajectory_controller/package.xml` 的构建元数据。
- Forbidden: `rkros_ws/src/trajectory_controller/src/**`、控制算法与参数、`pathFollower.cpp`、ROS1 仓库、其他已有软件包。

## Questions

### A. 模型输出契约

| # | 问题 | 结论 |
|---|------|------|
| A1 | `x/y` 是否为米、`yaw` 是否为弧度 | 是 |
| A2 | 坐标系是否为 `base_link`；`x` 前向、`y` 左向、`yaw` 左转为正 | 是；需记录 Lite3 方向取反 |
| A3 | 8 点是累计位姿还是逐步增量，点 0 是否原点 | 累计位姿，点 0 原点 |
| A4 | 相邻点时间是否固定 `dt=0.1 s` | 是 |
| A5 | 图像与 `/leg_odom2` 是否同一时钟源 | 是，统一用 ROS 时钟 |
| A6 | `inference_ms` 语义应为秒还是毫秒 | 改名 `inference_sec`，存储秒 |

### B. 接口范围

| # | 问题 | 结论 |
|---|------|------|
| B1 | 是否只定稿 `Trajectory` + `TrajectoryPoint` | 是 |
| B2 | `points` 固定 `[8]` 还是可变长度 | 固定 8 点 |
| B3 | 是否保持 `header.stamp=t_img`、`result_stamp=t_res` | 是 |
| B4 | 数值类型是否保持 `float64` | 是 |
| B5 | 是否加入逐点有效掩码、帧号或弧长字段 | 否 |

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | `x/y` 单位为米，`yaw` 为弧度 | 用户确认 A1 | 2026-08-13 |
| 2 | 轨迹坐标系为生成时刻的 `base_link`，方向遵循 ROS 左手系约定 | 用户确认 A2 | 2026-08-13 |
| 3 | Lite3 链路对 `angular.z` 存在取反；`jetson2motion` 已做 `-1 * angular.z`，控制侧不得再次取反 | 用户提示并查证 `Jetson2Motion.cpp` | 2026-08-13 |
| 4 | 轨迹为累计位姿，点 0 为原点 | 用户确认 A3 | 2026-08-13 |
| 5 | `dt=0.1 s` | 用户确认 A4 | 2026-08-13 |
| 6 | 图像与 odom 统一使用 ROS 时钟源 | 用户确认 A5 | 2026-08-13 |
| 7 | 首版只定稿 `Trajectory`/`TrajectoryPoint`，固定 8 点，`float64`，保持时间戳字段，不加额外掩码/弧长 | 用户确认 B 组 | 2026-08-13 |
| 8 | 当前 `D:\project\rkros_check\机器狗VLA` 是暂时工作空间，不参与编译；编译验证迁移到正式 ROS2 环境 | 用户说明 | 2026-08-13 |
| 9 | G0 联合构建要求控制器显式声明 C++17，并在 package.xml 声明 launch 运行依赖；不触碰控制算法和参数 | 目标模式下收敛可构建基线 | 2026-08-17 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-001 | D0 契约记录并获用户确认 | PLAN A/B 决策与 PRD D0 记录 | complete |
| AC-002 | 接口消息字段与确认契约一致 | `test/test_interface_contract.py` 在 Windows Python 与 WSL Python3 各 4 项通过 | complete |
| AC-003 | `robottrack_interfaces` 编译通过 | 在正式 ROS2 环境执行 colcon build | deferred |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| 单位/坐标系开发契约与模型真实语义不一致 | 保留当前用户确认契约，并在板端 Golden/模型侧配置核对时独立验证 | open |
| `dt=0.1 s` 与非均匀物理点距被混为一谈 | 明确 dt 是名义时间间隔；控制策略不得假设物理点距均匀 | open |
| 时钟源不一致 | 记录为接口约束，要求 runtime、图像与 odom 使用同一 ROS 时钟 | open |
