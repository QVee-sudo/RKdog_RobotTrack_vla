# task-audit-runtime-engine-0817 - PLAN

## Goal

审计 MiniCPM-RobotTrack 离线推理实现，形成常驻内存流式引擎的可执行重构与验证方案。

## Scope

Write set:

- `Harness/project/robottrack-runtime-engine-plan.md`
- `Harness/project/vla-development-roadmap.md`
- `Harness/project/architecture.md`
- 当前任务胶囊

Read-only source:

- `D:\project\v1.0.5b10\rknn3-model-zoo\examples\MiniCPM_RobotTrack/**`

Forbidden:

- 不修改单独的 model-zoo worktree。
- 不覆盖该 worktree 已有的 README 改动或未跟踪 ZIP。
- 不虚报缺少模型、Golden、板端二进制时无法执行的推理验证。
- 不把 ROS、Harness 或消息类型耦合进推理核心。

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | 保留现有 `RknnModel` RAII/tensor memory 实现，只把五模型所有权提升到 Engine PImpl | 现有底层封装已经支持多次 run，问题是外层函数生命周期 | 2026-08-17 |
| 2 | V0 Engine 只接收精确 384x384 contiguous RGB888 | 消除编码/stride/借用内存歧义，resize 属于 adapter/preprocess seam | 2026-08-17 |
| 3 | 本次临时 coarse 窗口包含 current；只有成功后才提交 current 到正式历史 | 与官方实时 `Policy` 的 append→pad 语义一致，失败不污染状态 | 2026-08-17 |
| 4 | instruction version/text 必须一致，版本递增时才重做 tokenize | 防止同版本文本漂移并提供确定 token cache | 2026-08-17 |
| 5 | Engine 单 owner、不内部并发；latest-frame depth-one 由 ROS Runtime worker 管理 | RKNN context 所有权明确，避免隐藏锁和并发 run | 2026-08-17 |
| 6 | Golden 数字门限必须来自改造前至少 10 次板端重复运行 | 当前 demo 只打印指标，本地无资产，不能凭空设容差 | 2026-08-17 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-001 | 五模型、Tokenizer、Policy、预处理、历史、token 和输出调用点定位到源码 | runtime engine plan §2-3 | complete |
| AC-002 | 定义最小公开 API、生命周期和 Engine-owned state | runtime engine plan §4-5 | complete |
| AC-003 | 31 帧 padding/ordering、instruction cache 和 failure semantics 可直接实现 | runtime engine plan §5-6 | complete |
| AC-004 | 给出兼容 wrapper、分阶段重构和 ROS 接入顺序 | runtime engine plan §7/§9 | complete |
| AC-005 | 每个关键要求有具体 Golden/单测/板端验证证据 | runtime engine plan §8 | complete |
| AC-006 | 路线图反映已审计但未实现、未验证的真实状态 | roadmap/architecture strict validation | complete |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| 本地无模型、Golden 和板端二进制 | 明确保留板端 Stage A 门禁，不以源码审计替代 | open |
| model-zoo 是单独且已有脏改动的 worktree | 等待显式写授权，实施时限制 write set 并保留用户文件 | open |
| 重构可能破坏离线批处理的路径去重性能 | 保留 compatibility wrapper；先分库/PImpl，再做 streaming path | open |
| NPU 重复运行存在未知数值方差 | 改造前 10 次重复运行后再冻结 Golden 阈值 | open |

## Implementation Phase Mini PRD (2026-08-17)

### Goal

在无实机、无目标板条件下完成 VLA-owned Runtime 框架：ROS 图像与指令进入
单 owner worker，经可替换 `InferenceEngine` 输出既有 `Trajectory` 契约；Mock
后端能够验证正常流、断流、非法图像、推理失败和非有限输出。未来 RKNN 接入只
新增 Engine 实现和 factory 分支，不修改 ROS/Controller/Supervisor 边界。

### Scope

- `robottrack_interfaces/msg/Instruction.msg`
- `robottrack_runtime/**`
- `robottrack_bringup/**` 的无硬件 Runtime launch/test/config
- Runtime/架构/路线图和当前任务证据

### Non-scope

- 不修改 model-zoo；不宣称 RKNN、Golden、NPU、目标板或实机通过。
- 不实现假的 RKNN 数值等价；Mock 轨迹只用于接口和安全流验证。
- 不调整硬件速度上限、lookahead 增益或运动主机模式。

### API and State Contract

| Surface | Type/behavior | Owner |
|---|---|---|
| `/rkros/vcam/image_raw` | `sensor_msgs/Image`; 接受任意正尺寸 `rgb8`/`bgr8`，按 Golden bicubic 规则转换为 384x384 contiguous RGB888 | Runtime adapter |
| `/robottrack/instruction` | `Instruction{uint64 version,string text}`；版本递增，同版同文为 cache hit，同版异文/回退拒绝 | Runtime core |
| `/robottrack/trajectory` | 既有固定 8 点 `Trajectory`; 仅成功且有限的推理递增 sequence 并发布 | Runtime core/adapter |
| `/robottrack/runtime_status` | `DiagnosticArray`; backend、ready、last fault、计数器、queue replacement 可观测 | Runtime adapter |
| Engine seam | `InferenceEngine::SetInstruction/Infer/ResetHistory`; 单 worker owner；失败不得推进 Engine 历史 | backend |

### Acceptance and Test Plan

| ID | Given / When / Then | RED/GREEN evidence | Status |
|---|---|---|---|
| AC-101 | 给定不同 Engine 实现，当 core 设置指令并处理合法 RGB 帧时，仅通过抽象接口得到固定 8 点结果和单调 sequence | `runtime_core_test` | complete |
| AC-102 | 给定版本回退、同版异文、非法 RGB、未来/过期时间、Engine failure/NaN，当处理时拒绝且不递增 sequence，后续合法输入可恢复 | `runtime_core_test` | complete |
| AC-103 | 给定多帧快于推理，当 worker 忙时只保留最新 pending frame，并记录 replacement；Engine 永远单线程调用 | `mailbox_test` + `test_runtime_faults.py::test_ac103_*` | complete |
| AC-104 | 给定 `rgb8`/`bgr8`、padded step 与任意正尺寸，当转换时输出精确 384x384 contiguous RGB；零尺寸、不支持编码和短 buffer 被拒绝 | `image_adapter_test` + ROS invalid-image fault test | complete |
| AC-105 | 给定 Mock backend、instruction、image、odom 和 safe enable，当启动无硬件 bringup 时最终 `/cmd_vel` 非零；停止/非法图像/推理失败后在现有 watchdog 内归零 | `test_mock_vla_loop.py` + Mock failure launch test | complete |
| AC-106 | 给定 `engine_backend=rknn` 但本构建未包含板端实现，当启动时明确 fail closed、无 trajectory，且诊断说明 backend unavailable | `test_runtime_faults.py::test_ac106_*` | complete |

Verification commands:

```bash
PYTHONNOUSERSITE=1 colcon build --symlink-install --packages-select \
  robottrack_interfaces robottrack_runtime trajectory_controller command_supervisor robottrack_bringup
PYTHONNOUSERSITE=1 colcon test --packages-select \
  robottrack_interfaces robottrack_runtime trajectory_controller command_supervisor robottrack_bringup
PYTHONNOUSERSITE=1 colcon test-result --verbose
```

Coverage gate: every AC has executable unit/launch coverage; C++ core tests run under the
existing strict-warning and sanitizer host commands before closeout. Board-only Golden and
performance rows remain `NOT RUN`, not failures of this host phase.

## RKNN Engine Integration Phase (2026-08-17)

### Assumptions and scope

- Primary deployment is RK3588 + RK1828 with RKNN3 Runtime/Toolkit `1.0.5b10`.
- Shared `rknn3-model-zoo` remains read-only; only the minimum Apache-2.0 implementation is
  mechanically vendored with provenance into `robottrack_runtime/vendor/` and then owned here.
- Host ROS builds keep RKNN disabled by default. Board builds opt in explicitly and provide
  RKNN3/tokenizers-cpp paths; missing dependencies fail at configure time.
- This phase does not claim target-board numerical parity, endurance, RTSP hardware behavior,
  Lite3 state mapping or robot motion acceptance.

### Acceptance

| ID | Criterion | Planned evidence |
|----|-----------|------------------|
| AC-201 | Five models, tokenizer and immutable Policy assets are engine-lifetime members | source review + AArch64 link probe | complete |
| AC-202 | Current RGB frame enters the transient 31-slot coarse window and produces current fine features; empty/pad/order/evict semantics match realtime Policy | `feature_history_test` RED→GREEN | complete |
| AC-203 | Instruction tokenization occurs only for a higher coherent version; failures preserve the prior snapshot | Runtime tests + Engine source contract; board execution pending | partial |
| AC-204 | History advances only after a finite 8x3 output and never grows beyond 31 | Host state tests + Engine source contract | complete |
| AC-205 | Default Host build remains independent of RKNN and `engine_backend=rknn` remains explicit fail-closed | ROS fault test | complete |
| AC-206 | Board-enabled factory constructs the real backend from ROS model/core parameters | AArch64 vendor link passes; full target ROS build pending | partial |
| AC-207 | Model directory contains all five pairs and Policy assets before Runtime starts | `rknn_assets_test` | complete |
| AC-208 | RTSP-decoded arbitrary RGB/BGR dimensions resize directly to exact 384x384 RGB using the offline Golden rule | `image_adapter_test` | complete |
| AC-209 | Small non-zero model P0 is normalized without weakening the strict published trajectory contract | `trajectory_adapter_test` + Host Golden values | complete |
