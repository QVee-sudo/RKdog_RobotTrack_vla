# task-implement-lite3-simulation-0818 - PLAN

## Goal

实现 Lite3 Gazebo 视觉 VLA 仿真包，补齐相机、里程计、场景与一键启动源码

## Scope

Write set:
- `rkros_ws/src/robottrack_sim/**`
- 仓库入口、工作空间说明、仿真搭建手册和项目架构/路线图
- 本任务 capsule 与前一仿真准备任务归档索引

Forbidden:
- 不安装 ROS、Gazebo、`rl_sar` 或其他本机环境依赖
- 不在 Windows/WSL 执行 colcon、Xacro 展开或 Gazebo 动态测试
- 不复制或修改上游 `rl_sar` 源码
- 不提交模型、生成目录、rosbag 或本地仿真证据

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | `rl_sar` 保持外部 underlay，并锁到 v3.2.0 对应提交 | 保持第三方所有权边界并让 Linux 拉取可复现 | 2026-08-18 |
| 2 | 在 Lite3 `TORSO` 上叠加前视 RGB 相机和 P3D 真值源 | 不改上游即可获得 VLA 图像和里程计输入 | 2026-08-18 |
| 3 | 用首个有效样本建立局部 `/leg_odom2` 原点 | 对齐现有控制器的局部 odom 合同 | 2026-08-18 |
| 4 | 总启动包含 Gazebo 与可选 Mock VLA，交互式 `rl_sim` 单独运行 | `rl_sim` 需要键盘 FSM 输入 | 2026-08-18 |
| 5 | 当前验收只覆盖仓库静态门，G0～G5 留给 Linux | 用户明确本机不安装依赖、不编译 | 2026-08-18 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-SIM-001 | 外部 Lite3 仿真依赖固定且不复制上游 | `third_party.repos` 固定 commit；包内仅派生覆盖 | passed |
| AC-SIM-002 | 前视相机合同和可辨识基础场景齐全 | 相机 Xacro、走廊 world、静态合同测试 | passed |
| AC-SIM-003 | 仿真真值可转换为 `/leg_odom2` | 独立四元数数学、适配节点、数学单测 | passed |
| AC-SIM-004 | 一条 launch 组合仿真和 Mock VLA，并统一仿真时钟 | launch 源码与静态合同测试 | passed |
| AC-SIM-005 | Linux 搭建步骤可复现且不虚报本机动态结果 | 手册记录精确 commit、构建/启动顺序及 NOT RUN 门 | passed |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| 当前维护机没有 ROS/Gazebo，无法证明运行时插件兼容 | 明确保留 G0～G5，Linux 首次构建逐门验证 | open |
| Gazebo Classic 已结束维护 | 仅作为 Humble/Lite3 过渡基线，首次闭环后再评估迁移 | accepted |
| `rl_sim` 策略资产或交互状态可能阻塞站立 | 锁上游提交，单独终端运行并先过 G1 手工低速门 | open |
| 相机插件话题或 P3D 速度语义需要运行时核验 | 手册给出话题、频率和方向检查，不以静态测试替代 | open |
