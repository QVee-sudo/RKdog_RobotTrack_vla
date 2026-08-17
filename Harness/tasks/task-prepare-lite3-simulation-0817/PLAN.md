# task-prepare-lite3-simulation-0817 - PLAN

## Goal

整理 Lite3 ROS 2 Humble Gazebo 视觉 VLA 仿真环境的 Linux 可执行搭建手册。

## Scope

Write set:

- `docs/Lite3视觉VLA仿真环境搭建.md`
- 本任务胶囊状态文件

Forbidden:

- 不修改第三方 `rl_sar` 共享源码
- 不把尚未实现的 `robottrack_sim` 描述为已可运行
- 不在本任务中实现仿真适配包或启动硬件控制

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| D-001 | 短期基线使用 `rl_sar v3.2.0` + Gazebo Classic | 该版本可确认包含 Lite3 描述、策略配置与 ROS 2 Gazebo 启动入口 | 2026-08-17 |
| D-002 | 相机先走 ROS 2 Image，RTSP 后置 | 隔离相机、网络编码和 VLA 闭环故障 | 2026-08-17 |
| D-003 | Nav2 不进入首轮闭环 | 当前局部轨迹控制只需图像、里程计和速度接口 | 2026-08-17 |
| D-004 | 派生描述和桥接进入未来 `robottrack_sim` 包 | 保持第三方仓库只读，形成项目自有接口边界 | 2026-08-17 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-001 | 明确上游选择、版本依据和维护风险 | 手册第 1、6、17 节 | passed |
| AC-002 | 提供 Linux 安装、构建、启动及分阶段验收命令 | 手册第 3～6、10～16 节 | passed |
| AC-003 | 对齐相机、里程计、轨迹、速度和安全监督接口 | 手册第 2、8、9、11 节 | passed |
| AC-004 | 区分 x86 mock、RK 板端 RKNN、DDS 与 RTSP | 手册第 11、12 节 | passed |
| AC-005 | 明示当前缺少的仿真代码，不制造已完成假象 | 手册第 1、8、10、18 节 | passed |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| Gazebo Classic 已停止维护 | 仅用于短期 Humble 基线，长期评估 Fortress/ros_gz | accepted |
| 上游 main 继续变化 | 使用 v3.2.0 建立基线，首次成功后记录 commit | mitigated |
| 当前没有 `robottrack_sim` | 手册显式设置 G2 前置条件并列出下一代码任务 | mitigated |
| Windows 无 ROS 2/Gazebo，无法实跑命令 | 完成静态一致性检查，Linux 上按门逐项验收 | accepted |
