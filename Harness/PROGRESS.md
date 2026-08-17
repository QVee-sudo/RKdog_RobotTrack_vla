# PROGRESS.md

Global task index. Load at session start to see what is active and what was done.

## Active Task

- task-audit-runtime-engine-0817

## Task Index

Non-archived tasks only (max 5). Archived tasks are listed in `Harness/tasks/_archive/INDEX.md` (see `Harness/specs/protocols/TASK_ARCHIVE.md`).

| ID | Goal | Phase | Closed |
|----|------|-------|--------|
| task-audit-runtime-engine-0817 | 审计并实现 MiniCPM-RobotTrack 常驻内存流式 Engine，接入 VLA Runtime | Validation | - |
| task-confirm-d0-output-contract-0813 | 确认 D0 输出契约并定稿编译 `robottrack_interfaces` | Validation | no |
| task-harden-trajectory-input-0817 | 强化 trajectory_controller 的轨迹与 odom 输入安全校验、严格插值范围和失效停车，并以纯 C++ 测试验证 | Verified | - |
| task-integrate-safe-ros-loop-0817 | 落实用户确认的 V0 控制基线、遥控优先安全边界、统一 Lite3 时钟、ROS2 构建环境和 supervisor ROS 闭环 | Verified | yes |
| task-prepare-lite3-simulation-0817 | 整理 Lite3 ROS2 Humble Gazebo 视觉 VLA 仿真环境的 Linux 可执行搭建手册 | Verified | - |

## Cross-Task Decisions

| Date | Decision | Reason |
|------|----------|--------|
| 2026-08-17 | 默认采用自然对话持续开发；多轮任务由 AI 在后台维护 Harness，WF 与 agent 委派仅在用户显式要求时启用 | 用户明确偏好直接对话，不手动管理工作流命令 |
| 2026-08-17 | 后续开发以 `Harness/project/vla-development-roadmap.md` 为路线图；先关闭 D0 构建契约，再完成控制安全底座、常驻 Runtime 和实机闭环 | 用户要求分析当前进度并开启持续开发目标模式 |
| 2026-08-17 | `Harness/project/architecture.md` 作为机器狗 VLA 业务架构权威入口，旧脚手架生成器内容不再适用 | 后续 Runtime、Controller、Supervisor 与 Bringup 需要统一责任和安全边界 |
| 2026-08-17 | Model-zoo 仅作只读来源与 Golden 基线；生产 RobotTrack Engine 的最小必要代码导入 VLA workspace 后重构 | 示例仓库不是 VLA 生产代码所有权边界 |
| 2026-08-17 | V0 采用 lookahead + image-time odom compensation；手柄活动立即禁用 VLA，恢复必须显式 enable | 用户确认控制基线并要求保留人工接管 |
| 2026-08-17 | RK1828 五模型、配套 weight、Policy 辅助资产及 ONNX/Golden 已在 VLA `model/` 中离线生成并校验；实机加载与连续推理仍待上板 | 提前关闭模型下载与转换风险，同时不把宿主机 Simulator 结果冒充板端验收 |
| 2026-08-17 | VLA-owned 五模型常驻 Engine、31 帧历史、token cache、资产门禁、RTSP 图像适配和硬件 launch 已实现；Host/交叉链接通过，板端数值与长稳仍待验证 | 关闭无硬件可完成的接入工作，同时保持目标板门禁诚实 |
