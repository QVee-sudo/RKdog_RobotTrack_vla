# task-harden-trajectory-input-0817 - PROGRESS

## Current

- Phase: Verified
- Next: ROS2 环境完成 `colcon build/test`；实机前统一 `/leg_odom2` 与相机时钟域。
- Blocker: ROS2/colcon 未安装；上游 `/leg_odom2` 使用 `RCL_STEADY_TIME`，相机使用节点 `now()`。

## Verification

- [x] GCC C++17 `-Wall -Wextra -Werror -pedantic`：8/8
- [x] ASan/UBSan：8/8，无发现
- [x] ROS adapter 与部署参数契约测试：3/3
- [x] 接口契约回归：4/4
- [x] XML / launch Python 语法检查
- [x] Harness task-state strict 与 Harness strict validation
- [ ] Humble `colcon build/test`（外部环境门禁，不在本任务中虚报）

## Log

| Date | Phase | Note |
|------|-------|------|
| 2026-08-17 | Intake | 确认 supervisor ROS API 尚未定稿，转向不依赖该决策的 controller 输入安全门禁 |
| 2026-08-17 | Design | 锁定纯 C++ 安全核心、严格 odom 插值范围和节点 fail-closed 接入范围 |
| 2026-08-17 | Test | 首轮发现 watchdog 浮点边界误判，加入仅覆盖数值舍入的 1ns 比较容差后通过 |
| 2026-08-17 | Verification | 安全核心严格编译与 Sanitizer 均 8/8，节点/配置契约 3/3，接口回归 4/4 |
| 2026-08-17 | Audit | 发现 Jetson2Motion odom 为 steady clock、vcam 为 node clock；记录为补偿闭环硬阻断 |
