# task-confirm-d0-output-contract-0813 - PROGRESS

## Current

- Phase: Validation
- Next: 在 Ubuntu 22.04 + ROS 2 Humble 环境执行 `colcon build` 验证（AC-003，deferred）
- Blocker: none（本机为 Windows，无 ROS2 编译环境，编译迁移到正式环境）

## Verification

- [x] 用户确认 D0 输出契约
- [x] 定稿 `robottrack_interfaces` 消息定义（README 与实际消息一致）
- [ ] `colcon build` 编译通过（deferred：待正式 ROS2 环境）

## Log

| Date | Phase | Note |
|------|-------|------|
| 2026-08-13 | Intake | 完成只读调查：部署方案、开发准备、脚手架、pathFollower 对照 |
| 2026-08-13 | Intake | 用户确认 A1-A5 与 B 组；记录 Lite3 `angular.z` 取反；A6 待澄清 |
| 2026-08-13 | Implementation | 按 A6 将 `inference_ms` 改名为 `inference_sec`；待编译验证 |
| 2026-08-13 | Implementation | 用户说明当前为暂时工作空间，不参与编译；编译验证迁移到正式环境 |
| 2026-08-13 | Verification | 修正 README，移除未定义的 Instruction/RobotTrackStatus/Service 描述 |
| 2026-08-13 | Verification | 记录 open risk：D0 单位/坐标系/dt 仍待模型侧或训练配置最终证实 |
| 2026-08-17 | Validation | 对齐 PRD、部署方案、消息注释和包说明：固定 8 点、float64、result_stamp、inference_sec |
| 2026-08-17 | Validation | 静态契约、package.xml 与 launch Python 解析通过；控制器显式启用 C++17 并补齐 launch 运行依赖 |
| 2026-08-17 | Validation | 本机 WSL Ubuntu 22.04 有 GCC/CMake，但缺少 ROS2 Humble 与 colcon；AC-003 继续 deferred |
| 2026-08-17 | Validation | 新增 ament pytest 接口契约测试；Windows Python 与 WSL Python3 均为 4/4 通过 |
