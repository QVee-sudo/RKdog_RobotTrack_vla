# PRD: machine-dog-vla

> **Audience**: AI + future you. Not for PM approval — for implementation and review.
> **Principle**: One page max. Use checkboxes, not prose. Negative definitions > positive definitions.
>
> Philosophy source: Miqdad Jaffer (OpenAI)'s lean PRD template for the AI era.

---

## 1. Why

让机器狗（Lite3）具备视觉语言指令驱动的局部轨迹跟随：MiniCPM-RobotTrack 输出 8 点低频局部轨迹，板端控制侧将其转换为受限的 `/cmd_vel`，复用现有 Lite3 运动链路，不重做底层运动控制。

## 2. MVP Scope

### v0.1 Must Be Able To

> Each item below should have a task capsule created from `Harness/tasks/_template/` with its own `PROGRESS.md` and `PLAN.md`.

- [x] D0 锁定首版开发契约（x/y/yaw 单位、正方向、dt、累计位姿、point0 原点约束）
- [x] 定稿并编译首版 `robottrack_interfaces`（`Trajectory` / `TrajectoryPoint`；其他消息与服务后续按功能补充）
- [ ] `robottrack_runtime` 常驻 RKNN 推理，接收内存图像并输出带时间戳的 8 点轨迹
- [x] `trajectory_controller` V0：lookahead + image-time odom compensation，含限幅、加速度限制、EMA、轨迹/odom 超时
- [x] `command_supervisor`：急停锁存、单一 VLA `/cmd_vel` 出口、人工接管、显式安全/使能门和断流停车
- [ ] 架空/低速实机闭环：RTSP → runtime → trajectory → controller → supervisor → `/cmd_vel` → jetson2motion → Lite3

### Explicitly Out of Scope

- SLAM/建图、全局导航、TF/odom 闭环（留到 V2）
- Nav2 全局或局部规划器
- GUI 与 ASR 语音交互（首版接口预留，不阻塞闭环）
- 修改 Lite3 底层步态/关节/运动算法

## 3. Decision Priorities

1. **Security Boundary** — 急停与人工接管优先于自动控制，安全条件不满足时持续输出零速度。
2. **Architecture Boundary** — 领域（VLA/控制）不依赖具体 harness/基础设施，harness 不做领域判断。
3. **Verifiability** — 新行为必须有测试或明确的板端/录包验证记录。
4. **Correctness** — 行为必须匹配部署方案中的接口、数据流、状态机与坐标/单位契约。
5. **Simplicity** — 只实现 V0 最小闭环，不为未来场景预建抽象。

## 4. Users & Usage Scenarios

| User Role | Core Scenario | Frequency | Pain Point |
| --- | --- | --- | --- |
| 研发工程师（自己） | 搭建并验证 VLA 闭环，记录板端性能与安全行为 | 每次开发/调试 | 推理低频与控制高频解耦、符号/单位契约未锁 |
| 机器狗使用者/演示 | 给出语义指令后，狗跟随局部轨迹移动并安全停车 | 演示/测试 | 断流或异常时需要可靠停车，避免失控 |

## 5. Acceptance Criteria

- [x] AC-001：给定带时间戳的 8 点轨迹，controller 在 20~50Hz 输出经限幅/加速度/EMA 处理的受限 `cmd_vel_raw`。
- [x] AC-002：轨迹或 odom 超时时 controller 停止输出有效控制；原始控制断流时 supervisor 在看门狗期限内持续输出零速度。
- [ ] AC-003：runtime/controller 拒绝 NaN/Inf、错误帧、异常时间戳或越界轨迹；supervisor 拒绝非有限或越界速度并停车。
- [x] AC-004：急停触发后锁存，必须显式复位且重新 enable 才能恢复非零 `cmd_vel`。
- [x] AC-005：安全 bringup 中最终 `/cmd_vel` 只由 `command_supervisor` 发布；不共同启动 `rkros_dog`/`ActionRobot`。
- [ ] AC-006：GUI/推理节点断线不影响板端停车看门狗。

## 5a. UI/API Contract Requirements

| Surface | Requirement | AC IDs |
| --- | --- | --- |
| API | `/robottrack/trajectory`：`Header header`（图像时刻，`frame_id=base_link`）、`Time result_stamp`、`float64 dt`、`TrajectoryPoint[8] points`、`float64 inference_sec`、`uint64 sequence_id`、`uint64 instruction_version` | AC-001 |
| State | `/robottrack/supervisor_status`：`DiagnosticArray`，可观测门状态、停车原因、人工接管与急停锁存 | AC-004 |
| API | `/robottrack/enable`：`SetBool`；`/robottrack/robot_safe`：`Bool`；`/robottrack/emergency_stop`：`Bool` true-only latch；`/robottrack/reset_emergency_stop`：`Trigger` | AC-004, AC-005 |

## 6. Non-Functional Requirements

| Dimension | Target | Measurement |
| --- | --- | --- |
| 控制频率 | 20~50 Hz | 控制 Timer 实际周期记录 |
| 推理频率 | 约 3 Hz（允许更慢） | 轨迹更新率与轨迹年龄 |
| 首版限幅 | max_vx=0.10 m/s，max_wz=0.20 rad/s | 架空测试记录后逐步提高 |
| 安全停车 | 超时/异常到零速度 | 停车响应时间记录 |

---

## Fill Completion Standard

- [ ] MVP and Non-goals are project facts; no `{{...}}` placeholders remain.
- [ ] Decision priorities guide tradeoffs, not generic platitudes.
- [ ] Every acceptance criterion has an AC ID and is verifiable by test, command, or manual step.
- [ ] UI/API contracts exist for any UI/API acceptance criterion.
- [ ] If implementation diverges from the PRD, update this file before changing code.
