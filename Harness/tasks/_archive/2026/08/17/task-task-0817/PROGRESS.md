# task-task-0817 - PROGRESS

Compact heartbeat. Update on phase changes, blockers, failures, and closeout.

## Status

- Phase: Archived

## Evidence

| Date | Phase | Note |
|------|-------|------|
| 2026-08-17 | RED | AC-301～304 测试先写；严格编译因 `polyline_lookahead.hpp/.cpp` 尚不存在而按预期失败 |
| 2026-08-17 | Integration RED | 5 包构建通过，但 2 条 ROS 闭环测试未产生非零速度；定位为旧门禁用 `target distance > 0.20m`，与 0.10m 连续前视冲突 |
| 2026-08-17 | GREEN | 停车/减速门禁改用轨迹剩余弧长；连续投影、单调进度、线段插值和自适应前视实现完成 |
| 2026-08-17 | Pure verification | `-Werror` 严格编译 4/4；ASan/UBSan 4/4，无 sanitizer 报告；节点契约 pytest 3/3 |
| 2026-08-17 | Review | 独立 reviewer PASS，无 high/critical；接受 delayed-odom 与 no-reverse 行为覆盖建议并补测，修正文档时钟陈述 |
| 2026-08-17 | Test correction | 首版 AC-305 行为测试错误要求转向首周期 `vx==0`；按既定“禁止负速度”契约改为 `0<=vx<=0.10` 和全样本非负 |
| 2026-08-17 | Full verification | 20/20 构建相关文件与 ASCII staging 哈希一致；5 包构建通过，完整 ROS 回归 30/30、0 error/failure/skip；独立 verifier PASS |
| 2026-08-17 | Reflector | 独立 reflector PASS；AC-301～305 主机侧证据闭环，无 high/critical 未决项 |
| 2026-08-17 | Residual risk | 自交路径前跳、动态前视/停车/减速/超时参数、`path_yaw` 语义和板端运动均保留到实机阶段 |
