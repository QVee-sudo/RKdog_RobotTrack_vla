# Machine Dog VLA Development Roadmap

## 1. Current Baseline

| Component | Code state | Verification state | Assessment |
|---|---|---|---|
| `robottrack_interfaces` | ROS 2 package defines fixed-size `TrajectoryPoint[8]` and trajectory timing/version fields | Humble build passes; contract tests 4/4 pass | D0 interface/build gate is closed |
| `trajectory_controller` | ROS 2 node plus independent C++17 safety and polyline-lookahead cores; implements strict contract checks, sequence ordering, bounded odom interpolation, freshness stop, monotonic arc-length progress, continuous target interpolation and first-test limits | Humble build passes; pure core tests 12/12, node contract tests 3/3 and synthetic closed-loop test pass | Host-side controller and integration baseline is verified; board/robot behavior remains open |
| `robottrack_runtime` | VLA-owned Engine 接口、Runtime core、单 worker/latest-frame mailbox、图像适配、Mock/不可用 RKNN backend 和 ROS 节点均已实现 | Humble 构建、核心单测、ROS 故障注入、Mock 全链路及 ASan/UBSan 通过；板端 RKNN/Golden 未运行 | 无硬件 Runtime 框架已闭环；真实 RKNN Engine 是下一阶段唯一推理替换点 |
| `command_supervisor` | Safety core plus ROS adapter owns final `/cmd_vel`; implements fail-closed enable/safe/estop/reset/watchdog and handle takeover | Humble build, 8 core tests and ROS transition integration test pass | Host-side final motion boundary is implemented and verified |
| `robottrack_bringup` | ROS 2 package launches only controller + supervisor with one deployed config source | Launch discovery and synthetic trajectory/odom closed loop pass | Safe host-only bringup exists; hardware bridge is deliberately excluded |
| `robottrack_sim` | External `rl_sar v3.2.0` lock, Lite3 camera overlay, P3D odom adapter, corridor world and Mock VLA launch are implemented | ROS-independent math/static contract tests pass on the repository maintainer; ROS/Gazebo build and motion are NOT RUN | Repository is ready to pull on Linux; G0-G5 dynamic gates remain open |
| Tests | Interface、Runtime、控制、安全监督和 bringup 的单元/launch 测试 | 全工作区 Humble 回归与 Runtime sanitizer 检查通过 | Host-side regression harness is active |

The reusable MiniCPM-RobotTrack example exists under
`D:\project\v1.0.5b10\rknn3-model-zoo\examples\MiniCPM_RobotTrack`, but its public
API is still an offline `run_robot_track_sequence()` batch operation. Five RKNN
models, tokenizer, policy assets, image-file preprocessing and output-file saving
are owned by one call. It is not yet a persistent in-memory inference engine.

## 2. Blocking Gaps

### P0: Build and contract closure

- [x] Run `colcon build` for interfaces, controller, supervisor and bringup in
  Ubuntu 22.04 + ROS 2 Humble (ASCII WSL staging is required by Humble rosidl).
- [x] Make the controller's required C++17 standard explicit and add its launch/runtime
  dependencies to package metadata.
- [x] Align PRD and deployment API tables with the implemented contract:
  `TrajectoryPoint[8]`, `float64`, `result_stamp`, and `inference_sec`.
- [x] Add a repeatable interface contract test and connect it to the ament pytest chain.
- [x] Reconcile D0 acceptance status: the first two criteria are complete; compilation
  remains deferred.

### P0: Motion safety

- [x] `command_supervisor` is the single VLA `/cmd_vel` owner with emergency-stop
  latch, explicit reset/enable, robot-safe gate, watchdog, handle takeover and
  continuous zero output while unsafe.
- [x] The controller rejects NaN/Inf, invalid frames/timestamps, stale odom and
  out-of-order results before accepting a trajectory.
- [x] Odom lookup rejects timestamps outside the buffer instead of clamping to the
  oldest/latest sample.
- [x] Controller first-test yaw limit is aligned to `0.20 rad/s`.
- [x] Lite3 `/leg_odom2` and related frame messages use the `Jetson2Motion` node
  clock; the transfer package rebuild passes.
- `path_yaw` is stored but unused; the intended semantics of model yaw must be
  explicitly accepted or removed from controller behavior.

### P1: Architecture and documentation drift

- [x] V0 uses continuous polyline projection/interpolation plus image-time odom
  compensation; P1-P4 open-loop speed estimation is no longer the selected baseline.
- [x] `robottrack_runtime.yaml` and `command_supervisor.yaml` use ROS 2
  `ros__parameters` and are exercised by launch tests.
- Controller configuration is duplicated under the controller package and
  bringup placeholder, creating a drift risk.
- [x] Replace the inherited scaffold-generator architecture template with a business
  architecture dedicated to the VLA runtime/control/safety boundary.

## 3. Recommended Controller Decision

Use continuous polyline lookahead + odom compensation as the confirmed V0
baseline. Track monotonic arc-length progress and interpolate the target within
line segments; do not add unconstrained spline fitting before hardware evidence
shows it is needed.

Reasoning:

- The model-to-command latency is about 300 ms, so image-time compensation is a
  first-closure requirement rather than a later optimization.
- Training-derived trajectory point spacing can vary, weakening a controller that
  assumes every point is exactly `dt=0.1 s` apart.
- The current method remains lightweight and does not require TF, SLAM or Nav2.

Do not run this controller on hardware until input validation, stale-odom handling,
safe limits, automated tests and `command_supervisor` are present.

## 4. Execution Roadmap

### G0 — Close the buildable baseline

Deliverables:

- [x] Humble build of interfaces, controller, supervisor and bringup.
- Contract documents match message definitions.
- Controller strategy decision is recorded.
- D0 task is either verified and closed or carries a precise external blocker.

Gate:

- `colcon build --symlink-install --packages-select robottrack_interfaces trajectory_controller`
  succeeds with zero errors.

### G1 — Harden and test trajectory control

Deliverables:

- [x] Extract trajectory validation and odom buffering/interpolation from the ROS callback shell.
- [x] Reject non-finite and invalid trajectory/time/frame data.
- [x] Add odom freshness and interpolation-range checks.
- [x] Enforce first-test limits (`vx <= 0.10 m/s`, `|wz| <= 0.20 rad/s`).
- Define terminal stop, sequence ordering and model-yaw behavior.
- [x] Extract and test continuous projection, monotonic progress, adaptive
  lookahead, segment interpolation, end clamping and invalid-input rejection.
- [x] Add safety-core unit tests covering valid, stale, invalid, ordering,
  interpolation, pruning and clock-edge cases.

Gate:

- Unit tests pass and synthetic trajectory/odom input never emits an invalid or
  out-of-limit `cmd_vel_raw`.

### G2 — Implement the independent safety supervisor

Deliverables:

- [x] Transport-independent core for enable/safety state, manual-over-auto selection,
  emergency-stop latch, watchdog, finite checks and final limits.
- [x] Native GCC strict-warning tests plus ASan/UBSan coverage of the core safety paths.
- [x] ROS 2 `command_supervisor` package.
- [x] Single VLA `/cmd_vel` publisher.
- [x] Latched emergency stop with explicit reset.
- [x] Enable/safety arbitration, raw-command watchdog, finite/range checks and continuous
  zero output when unsafe.
- [x] Tests for timeout, NaN/Inf, emergency stop, reset and manual takeover.

Gate:

- Every unsafe transition results in bounded-time zero velocity, and non-zero
  output is impossible until all gates are satisfied.

### G3 — Build bringup and synthetic closed-loop verification

Deliverables:

- [x] Real `robottrack_bringup` package and launch file.
- [x] One authoritative deployed configuration source per node.
- [x] Synthetic trajectory and odom publisher in launch testing.
- [x] Recorded evidence for 20 Hz control, timeout-to-zero and
  supervisor ownership.

Gate:

- Controller-to-supervisor flow passes without connecting `jetson2motion` or the
  motion host.

### G4 — Extract a persistent RobotTrack engine

Deliverables in the VLA-owned `robottrack_runtime` package:

- [x] Audit the current five-model/file-batch lifecycle and define the minimal
  persistent engine, streaming history, token-cache and failure contracts in
  `Harness/project/robottrack-runtime-engine-plan.md`.
- [x] Stable `InferenceEngine` seam and factory-owned backend selection.
- [x] Arbitrary-size RGB/BGR input with Golden-compatible bicubic conversion to the exact
  384x384 Engine contract, strict output validation and versioned instruction cache semantics.
- [x] Single inference owner and latest-frame replacement policy, verified with a delayed Mock backend.
- [x] Real `RobotTrackEngine` lifecycle: initialize five models once, infer many times, release once.
- [x] Real 31-frame feature history and Tokenizer cache implementation.
- Golden parity against the existing offline example before ROS integration.
- [x] Minimal source import with original license notices and source-commit provenance;
  the model-zoo checkout remains unchanged.

Gate:

- Repeated inference matches Golden tolerance, does not reload models per frame,
  and runs stably without unbounded memory growth.

The VLA workspace now contains Host Golden tensors, fixed-revision source assets and all
five RK1828 model pairs. Target Runtime repetition variance is still unknown: capture at
least ten runs on RK3588 + RK1828 before freezing the board acceptance threshold.

### G5 — Implement the ROS runtime adapter

Deliverables:

- [x] `robottrack_runtime` ROS 2 package using the replaceable Engine interface.
- [x] Image subscription, instruction snapshot, queue depth 1, timestamps, sequence IDs,
  inference metrics, trajectory publication and observable status.
- [x] Failure paths publish status and stop producing valid trajectories without
  weakening supervisor safety.
- [x] Mock image/instruction-to-final-`/cmd_vel` launch test and timeout-to-zero test.

Gate:

- In-memory camera frames produce contract-valid trajectories continuously; stale
  or failed inference causes the downstream watchdog to stop motion.

### G6 — Board and robot acceptance

Order:

1. Offline Golden comparison on the target RKNN runtime.
2. Board-only long-running inference and resource measurement.
3. Controller + supervisor with recorded data and no motion host.
4. `jetson2motion` connected with the robot suspended/protected.
5. Low-speed open-space test.
6. Disconnect, crash, emergency-stop, takeover and recovery tests.

Gate:

- The full RTSP-to-Lite3 path meets functional and safety acceptance criteria,
  including the verified `angular.z` sign and reliable stop behavior.

## 5. Immediate Next Action

The host-side Runtime implementation is complete: the VLA workspace owns the persistent
RKNN Engine, 31-frame history, token cache, RGB/BGR resize adapter, RTSP hardware launch,
control/safety chain and Mock regression loop. When hardware returns, build the RKNN-enabled
ROS package on RK3588, verify the five local RK1828 pairs against the target Runtime, capture
Golden/repetition/latency/RSS evidence, then proceed through protected low-speed acceptance.
Model-zoo remains read-only; Host/cross-link evidence is not board or robot acceptance.
