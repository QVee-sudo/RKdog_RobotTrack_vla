# task-audit-runtime-engine-0817 - PROGRESS

## Current

- Phase: Validation
- Next: 在 RK3588 + RK1828 目标环境完成 RKNN-enabled ROS 构建、Golden 重复推理、性能和长稳验证。
- Board gate: 本地已有固定 revision 原始权重、ONNX/Golden、五组 RK1828 `.rknn/.weight` 和 Toolkit Simulator 报告；目标板 Runtime/固件、连续推理和机器人运动仍为 `NOT RUN`。

## Verification

- [x] 外部 model-zoo 调用链、public API、branch/HEAD 与 dirty state 审计；全程只读
- [x] `Instruction.msg` 和 Engine/Runtime 状态、失败、序列与并发契约
- [x] AC-101/102 Runtime core RED→GREEN
- [x] AC-103 latest-frame replacement：mailbox 单测 + 慢 Mock ROS 故障注入
- [x] AC-104 RGB/BGR/padded/非法图像：单测 + ROS 入口闭锁
- [x] AC-105 Mock image→trajectory→controller→supervisor→`/cmd_vel`，断流超时归零
- [x] AC-105 Mock inference failure：无 trajectory，诊断 `ready=false`
- [x] AC-106 `rknn_unavailable`：无 trajectory，诊断明确不可用
- [x] C++ core `-Werror` + ASan/UBSan：3 + 2 + 1 tests passed
- [x] 五模型常驻 Engine、Tokenizer/Policy 生命周期、31 帧历史、真实 factory 与 ROS 资产/core-mask 参数
- [x] AArch64 RKNN3 + RKCP + tokenizers 真实库链接探针通过；Host 严格语法检查通过
- [x] RTSP 后任意尺寸 RGB/BGR bicubic 输入，以及 Golden P0 刚体归一化单测
- [x] 全工作区 Humble build/test/test-result：5 packages，29 tests，0 errors/failures/skips
- [x] 新增 image/trajectory adapters 严格 `-Werror` + ASan/UBSan：3 + 2 tests passed
- [x] Harness task-state strict、Harness strict、5 个 package.xml parse、`git diff --check`
- [x] 31 帧窗口与官方实时 Policy 对齐：current coarse 参与本次临时窗口，推理成功后才提交；定向 RED→GREEN 与 ASan/UBSan 通过

## Evidence Log

| Date | Phase | Note |
|------|-------|------|
| 2026-08-17 | Audit | 五模型在单次 sequence 内复用、跨调用销毁；原 public API 仅 JSONL/file batch |
| 2026-08-17 | RED | `Instruction.msg`/Runtime sources 缺失；随后 Runtime ROS executable 与 Mock launch 缺失，测试按预期失败 |
| 2026-08-17 | GREEN | Engine seam、Runtime core、image adapter、mailbox、Mock 和 ROS node 定向测试通过 |
| 2026-08-17 | Fault | 覆盖版本冲突、非法/过期/未来帧、NaN/P0、推理失败、慢推理替帧与 RKNN 未接入 |
| 2026-08-17 | E2E | Mock Runtime 驱动现有控制/监督链产生限幅非零速度，停止图像后 watchdog 归零 |
| 2026-08-17 | Sanitizer | Runtime core/image adapter/mailbox 在 ASan/UBSan 下 6 个测试通过 |
| 2026-08-17 | Assets | ModelScope 三组固定 revision 通过 SHA256；五组 RK1828 模型与辅助资产已用 Toolkit 1.0.5b10 生成，10 个部署文件 SHA256 已固化 |
| 2026-08-17 | Resume | 用户确认按建议进入真实 Engine 接入；共享 Model Zoo 继续只读，生产实现归 VLA workspace 所有 |
| 2026-08-17 | Engine | 导入 Apache-2.0 最小实现并重构为五模型常驻 PImpl；Host 默认关闭、板端显式 RKNN3 条件编译 |
| 2026-08-17 | Cross-link | `aarch64-linux-gnu-g++` 成功闭合 RKNN3 API、RKCP 运行依赖和 tokenizers 两个静态库 |
| 2026-08-17 | Camera seam | Runtime 可把 RTSP 解码后的任意正尺寸 rgb8/bgr8 按离线规则缩放；新增硬件组合 launch |
| 2026-08-17 | Contract | Host Golden 显示模型 P0 有约 2e-4 数值噪声；适配器改为 P0 刚体归一化后继续执行严格原点门禁 |
| 2026-08-17 | Final Host gate | 5 packages / 29 tests 全绿；AArch64 完整适配层链接、10 个 RK1828 文件 SHA256、Harness strict 与 diff check 通过 |
| 2026-08-17 | History contract | 发现 VLA `Pack` 比官方实时 Policy 晚一帧；改为 committed history + current 的临时窗口，失败仍不提交；单测先红后绿 |

## Remaining Hardware Work (`NOT RUN`)

- 目标板改造前 Golden 重复基线与数值阈值
- 目标板长稳、延迟/RSS/NPU 指标和实机保护验收
