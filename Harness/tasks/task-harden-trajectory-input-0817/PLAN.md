# task-harden-trajectory-input-0817 - PLAN

## Goal

在不改变现有 lookahead 控制算法的前提下，强化 `trajectory_controller`
的轨迹与 odom 输入安全边界，并以无 ROS 依赖的纯 C++ 测试验证。

## Scope

Write set:

- `rkros_ws/src/trajectory_controller/include/trajectory_controller/**`
- `rkros_ws/src/trajectory_controller/src/**`
- `rkros_ws/src/trajectory_controller/test/**`
- `rkros_ws/src/trajectory_controller/CMakeLists.txt`
- `rkros_ws/src/trajectory_controller/config/path_follower.yaml`
- `rkros_ws/src/robottrack_bringup/config/trajectory_controller.yaml`
- `rkros_ws/src/trajectory_controller/README.md`
- 当前任务胶囊与 VLA 路线图

Forbidden:

- 不改变 lookahead、加速度限制或 EMA 控制公式。
- 不决定 P1-P4 与 lookahead 的产品基线。
- 不安装 ROS2，不宣称未经 `colcon` 证明的 ROS 构建通过。
- 不修改模型、Lite3 运动主机或最终 `/cmd_vel` 接口。

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | 轨迹安全校验与 odom 缓冲/插值提取为标准 C++17 核心 | 当前环境可用 GCC 与 Sanitizer 验证，ROS shell 只负责消息映射 | 2026-08-17 |
| 2 | 固定校验 `frame_id=base_link`、`dt=0.1`、P0 原点、有限值和 `image <= result <= now` | 这些均为已冻结 D0 契约和架构安全不变量 | 2026-08-17 |
| 3 | 同一 instruction version 的 sequence 必须递增；instruction version 不得回退；结果时间必须递增 | 拒绝重复/乱序轨迹，同时允许新指令版本重置 sequence | 2026-08-17 |
| 4 | odom 时间戳必须严格递增，查询只允许在 `[oldest,newest]` 内插值 | 禁止旧实现对越界图像时间静默夹取首尾样本 | 2026-08-17 |
| 5 | 新增 odom freshness 默认 0.20 秒，并把首轮 yaw 上限对齐为 0.20 rad/s | 对齐架构第一阶段硬件安全界限 | 2026-08-17 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-001 | 错误帧、dt、时间顺序、非有限点或非原点 P0 被拒绝 | `controller_safety_test`: contract/timestamp/non-finite cases | complete |
| AC-002 | 重复/回退 sequence、instruction version 或 result timestamp 被拒绝 | `controller_safety_test`: trajectory ordering | complete |
| AC-003 | 非有限、重复或乱序 odom 被拒绝；缓冲外查询失败而非夹取 | `controller_safety_test`: odom rejection/strict range | complete |
| AC-004 | 合法 odom 在位置和跨 ±pi yaw 上正确插值，过期/future odom 判为不新鲜 | `controller_safety_test`: interpolation/freshness | complete |
| AC-005 | ROS node 使用安全核心；轨迹或 odom 门禁失败时发布精确零速度 | `test_node_safety_contract.py` 3/3 + 源码审查 | complete |
| AC-006 | GCC `-Wall -Wextra -Werror -pedantic` 与 ASan/UBSan 均通过 | WSL GCC 8/8 twice, Sanitizer no findings | complete |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| ROS2/colcon 不可用，节点适配尚不能真实编译 | 保留 D0 构建门禁；当前只声明纯核心已编译和适配源码已静态验证 | open |
| sequence 在 Runtime 进程重启后的复位语义未冻结 | 新 instruction version 可复位；同版本进程重启行为留给 Runtime API 任务确认 | open |
| 轨迹空间范围尚无训练侧依据 | 本任务不猜测最大 x/y/yaw；先关闭已冻结契约和数值/时间安全缺口 | open |
| 上游 odom 与相机时间戳来自不同 ROS clock domain | 已记录为实机闭环硬阻断；控制器 fail closed，等待修改上游生产者 | open |
