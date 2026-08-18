# Machine Dog VLA Architecture

## 1. Purpose and Scope

This document is the authoritative business architecture for the machine-dog VLA
project. It defines ownership, data flow, safety boundaries and verification seams
for MiniCPM-RobotTrack + RKROS + Lite3.

The system converts a visual-language instruction into a short local reference
trajectory and then into a safely arbitrated velocity command. It does not replace
Lite3 gait, joint, posture or motion-host control.

Out of scope for the first closed loop:

- SLAM, mapping, global navigation and Nav2.
- TF/odom global trajectory tracking.
- Changes to Lite3 gait or joint algorithms.
- GUI and ASR as prerequisites for safe autonomous motion.

## 2. Interface Decoupling

- RKNN model execution is a reusable persistent engine; the ROS Runtime node is an
  adapter that owns subscriptions, publications, timestamps and parameters.
- Trajectory validation and control mathematics are testable core logic; the ROS
  controller shell converts messages and schedules callbacks/timers.
- Supervisor policy and state transitions are testable independently from ROS;
  the node shell owns topic/service transport and periodic publication.
- Domain packages do not depend on Harness files, task state or AI workflow code.
- Custom interfaces protect real process and ownership boundaries. Do not create a
  custom message, service or abstraction until a current producer/consumer contract
  requires it.

## 3. State Design

- Long-lived state is explicit and has one owner: Runtime owns model/history/token
  state, Controller owns trajectory/odom/control state, and Supervisor owns safety
  and arbitration state.
- Cross-callback data is transferred as immutable snapshots or protected by a
  clearly documented synchronization mechanism.
- State changes that affect motion are represented as named transitions and are
  covered by tests; they are not inferred from scattered booleans at publication
  time.
- Filesystem configuration is startup input, not live safety state. ROS timestamps,
  freshness and robot mode remain runtime state.
- Avoid speculative abstraction: use the smallest core/adapter boundary that makes
  ownership, testing and failure behavior explicit. Do not add plugin frameworks,
  generic navigation layers, service containers or unused future-state machinery.

## 4. Deployment Boundary

| Host | Owns | Must not own |
|---|---|---|
| Windows interaction host | Future GUI, ASR, instruction entry and visualization | Real-time motion safety |
| Ubuntu 22.04 development host | ROS2/RKROS build, test, deployment and rosbag analysis | Runtime safety after deployment |
| RK3588 + RK1828 perception platform | Camera input, persistent VLA inference, trajectory control, command supervision | Lite3 gait/joint control |
| Lite3 motion host | Existing UDP command handling, gait, joints and body stabilization | VLA inference or semantic decisions |

Large models, firmware and SDK assets remain external. This repository owns ROS2
integration code, configuration, tests and references to those assets.

## 5. Runtime Data Flow

```text
/rkros/vcam/image_raw                 instruction snapshot
           |                                  |
           +----------> robottrack_runtime <--+
                              |
                    /robottrack/trajectory
                              |
/leg_odom2 ----------> trajectory_controller
                              |
                    /robottrack/cmd_vel_raw
                              |
manual / mode / robot state -> command_supervisor <- emergency stop
                              |
                          /cmd_vel
                              |
                         jetson2motion
                              |
                         Lite3 motion host
```

The Windows GUI is an optional client. Disconnecting it must not disable the
board-side watchdog, emergency-stop latch or zero-command behavior.

## 6. Component Ownership

### 6.1 `robottrack_interfaces`

Owns wire contracts only. The first frozen contract contains:

- `TrajectoryPoint`: `float64 x/y/yaw` in metres/radians.
- `Trajectory`: image timestamp, inference-result timestamp, nominal `dt`, exactly
  eight cumulative local poses, inference duration, sequence ID and instruction
  version.

It does not own model logic, control logic or safety policy. Instruction, status,
enable and emergency-stop interfaces are added only with the features that consume
them.

### 6.2 `robottrack_runtime`

Owns:

- A stable `InferenceEngine` interface and factory; real RKNN, deterministic Mock
  and unavailable/fail-closed backends share the same Runtime boundary.
- Converting arbitrary positive-size `rgb8`/`bgr8` input to owned contiguous
  384x384 RGB888 with the Golden-compatible bicubic resampler.
- Defining the 31-frame/history and instruction-version cache semantics that the
  real RKNN backend must implement.
- A single inference owner with queue depth one; a newer pending frame replaces an
  older pending frame.
- Validating model output shape and finite values before publishing a trajectory.
- Publishing observable initialization, inference, instruction and fault status.

It does not publish velocity commands and must not weaken downstream safety when
inference fails.

### 6.3 `trajectory_controller`

Owns:

- Consuming the newest valid eight-point local trajectory.
- Buffering odom and aligning the image-time trajectory with current robot motion.
- Producing a bounded `cmd_vel_raw` at 20-50 Hz.
- Rejecting invalid frame IDs, timestamps, numeric values, sequence ordering and
  compensation requests outside the odom buffer.
- Stopping raw output when trajectory or odom freshness requirements fail.

It does not publish final `/cmd_vel`, arbitrate human control or reset an emergency
stop.

The confirmed V0 controller strategy is continuous polyline lookahead plus
image-time odom compensation. The controller projects the compensated robot
pose onto the trajectory, keeps arc-length progress monotonic, and interpolates
the target inside a segment using an adaptive 0.10-0.20 m lookahead. It does not
fit a spline. P1-P4 open-loop speed estimation remains an archived alternative,
not the implementation baseline.

### 6.4 `command_supervisor`

Owns the final motion safety boundary:

- The only automatic publisher of `/cmd_vel`.
- Latched emergency stop and explicit reset.
- Enable state, robot-mode checks and manual/automatic ownership arbitration.
- Raw-command freshness, finite-value checks and final velocity limits.
- Continuous zero output whenever any required safety condition is false.
- Best-effort depth-one output compatible with the existing `jetson2motion`
  subscriber.

It must remain effective when Runtime, controller, GUI or network clients stop.

### 6.5 `robottrack_bringup`

Owns launch composition and the authoritative deployed parameter set. Component
packages may retain standalone development defaults, but deployed values have one
source of truth under bringup.

Bringup must prevent competing automatic `/cmd_vel` publishers. Existing
`rkros_dog_node` follow output is disabled or remapped to a supervisor input before
autonomous motion is enabled.

### 6.6 `robottrack_sim`

Owns the repository-side Lite3 simulation overlay without copying or modifying
the upstream locomotion repository:

- Pins `fan-ziqi/rl_sar` to `v3.2.0` as an external underlay.
- Extends the upstream Lite3 description with a 640x480, 10 Hz forward RGB camera.
- Publishes Gazebo ground truth through a first-sample-zeroed `/leg_odom2` adapter.
- Provides a deterministic corridor world and one launch entry for Gazebo plus the
  optional Mock VLA/control chain with simulation time.

The interactive `rl_sim` locomotion process remains a separate terminal because
it owns keyboard FSM input. This package does not claim ROS/Gazebo verification
until the Linux G0-G5 gates are executed.

## 7. Interface Contract

| Direction | Interface | Type / status | Owner |
|---|---|---|---|
| Camera -> Runtime | `/rkros/vcam/image_raw` | `sensor_msgs/msg/Image` | Existing camera/RKROS integration or `robottrack_sim` |
| Instruction -> Runtime | `/robottrack/instruction` | `robottrack_interfaces/msg/Instruction` (`version`, `text`) | Runtime |
| Runtime -> Controller | `/robottrack/trajectory` | `robottrack_interfaces/msg/Trajectory` | Frozen first contract |
| Odom -> Controller | `/leg_odom2` | `nav_msgs/msg/Odometry` | Existing Lite3 transfer node or `robottrack_sim` |
| Controller -> Supervisor | `/robottrack/cmd_vel_raw` | `geometry_msgs/msg/Twist` | Controller |
| Supervisor -> Lite3 bridge | `/cmd_vel` | `geometry_msgs/msg/Twist` | Supervisor only |
| Runtime -> observers | `/robottrack/runtime_status` | `diagnostic_msgs/msg/DiagnosticArray` | Runtime |
| Supervisor -> observers | `/robottrack/supervisor_status` | `diagnostic_msgs/msg/DiagnosticArray` | Supervisor |
| Client -> Supervisor | `/robottrack/enable`, emergency-stop/reset interfaces | Implemented service/topic contract | Supervisor |

### 7.1 Trajectory coordinates and time

- Frame: image-capture-time `base_link`.
- Axes: `x` forward, `y` left, positive yaw left.
- Units: metres and radians.
- Points: exactly eight cumulative poses; P0 is the origin.
- Nominal `dt`: 0.1 seconds. Physical point distance may vary with velocity and
  curvature and must not be treated as uniformly spaced distance.
- `header.stamp`: image capture time.
- `result_stamp`: inference completion time.
- Image, result and odom stamps must use the same ROS clock domain.
- Lite3 `Jetson2Motion.cpp` now stamps `/leg_odom2` and the other messages from the
  same UDP frame with one node-clock `now()` value, matching `rkros_vcam`'s ROS
  clock domain. The controller still rejects future/out-of-window timestamps.
- `jetson2motion` performs the single required sign inversion for `angular.z`; no
  upstream node performs another inversion.

## 8. Concurrency and Freshness

### Runtime

```text
ROS image callback -> replace latest pending frame
instruction callback -> replace immutable instruction snapshot
single inference worker -> consume newest snapshot -> publish result
```

The image callback must not block on RKNN inference. RKNN contexts have one owner;
no concurrent run is allowed on the same engine.

### Controller

Odom callback appends to a bounded time buffer, trajectory callback replaces the
current trajectory snapshot, and a 20-50 Hz timer computes output. The first
implementation may use a single-threaded executor; moving to a multithreaded
executor requires explicit synchronization around all shared state.

### Supervisor

A fixed-rate timer owns final output. Input callbacks update snapshots only. Each
timer tick evaluates the complete safety predicate and publishes either one bounded
command or zero.

## 9. Validation Responsibility

Validation is layered; later layers do not trust earlier layers blindly.

| Data | Producer validation | Consumer validation | Final safety check |
|---|---|---|---|
| Image | Encoding, dimensions, timestamp | Runtime conversion succeeds | Inference watchdog expires if no result |
| Trajectory | Runtime shape and finite check | Controller frame/time/range/sequence/odom-window check | Raw-command watchdog in Supervisor |
| `cmd_vel_raw` | Controller finite values and configured limits | Supervisor finite, freshness, mode and final-limit checks | Zero output on any failure |
| `/cmd_vel` | Supervisor is sole owner | `jetson2motion` SDK clamps as last hardware boundary | Emergency stop/manual takeover remains higher priority |

## 10. Safety Invariants

1. Only `command_supervisor` publishes the automatic final `/cmd_vel`.
2. Missing, stale, invalid or contradictory state produces zero velocity.
3. Emergency stop is latched and cannot clear from ordinary enable or reconnect.
4. Manual takeover and unsafe robot mode override autonomous commands.
5. Runtime and GUI failure cannot disable board-side stopping behavior.
6. A future timestamp, clock-domain mismatch or odom lookup outside the buffer is
   rejected; it is not silently clamped to an unrelated sample.
7. NaN/Inf never crosses a component boundary as a valid motion value.
8. First hardware tests enforce `|linear.x| <= 0.10 m/s` and
   `|angular.z| <= 0.20 rad/s` until recorded acceptance raises them.
9. `angular.z` direction is inverted exactly once, inside existing
   `jetson2motion`.
10. Node shutdown, mode change and input timeout converge to repeated zero output.

## 11. Supervisor State Model

```text
DISABLED ------ enable + safe ------> AUTO_READY
AUTO_READY ---- manual takeover ----> MANUAL
MANUAL -------- release + safe -----> AUTO_READY or DISABLED
any state ----- emergency stop -----> ESTOP_LATCHED
any state ----- invalid/stale/fault -> FAULT_STOP
ESTOP_LATCHED - explicit reset + safe -> DISABLED
FAULT_STOP ---- fault cleared + safe -> DISABLED
```

Only `AUTO_READY` or an explicitly authorized manual state may produce non-zero
output. All other states publish zero.

## 12. Verification Architecture

| Layer | Required evidence |
|---|---|
| Interface | Contract test plus Humble `colcon build/test` |
| Controller core | Pure unit tests for transforms, lookup, limits and invalid input |
| Controller ROS shell | Synthetic trajectory/odom and timer-frequency checks |
| Supervisor core | State-transition, latch, timeout, arbitration and limit tests |
| Controller + Supervisor | ROS integration/rosbag evidence without motion host |
| Runtime engine | Existing offline Golden parity and repeated-inference stability |
| ROS Runtime | In-memory image, latest-frame replacement and timestamp evidence |
| Simulation source | Python math tests, XML/Xacro parsing and static launch/interface contracts |
| Simulation runtime | Linux Xacro expansion, Gazebo plugins, camera/odom rates and Mock closed loop |
| Board | Latency, update rate, memory/NPU use and long-running stability |
| Robot | Suspended then low-speed tests for sign, stop, takeover and recovery |

Narrow checks do not prove broader gates: static parsing does not prove ROS build,
and a successful ROS build does not prove board or robot safety.

## 13. Configuration Ownership

- Interface constants that define the wire contract live in message definitions and
  PRD/API documentation.
- Standalone node defaults live with the component package.
- Deployed values live in `robottrack_bringup/config` and are loaded by bringup.
- Safety limits are enforced independently by controller and supervisor; the
  supervisor's final limits cannot exceed approved hardware-test limits.
- Model paths, device selection and RKNN version are deployment configuration, not
  hard-coded source paths.

## 14. Open Gates

| Gate | Current state | Required resolution |
|---|---|---|
| D0 ROS build | Complete | Humble build/test passes in ASCII WSL staging; direct Chinese-path rosidl build is unsupported |
| Controller baseline | Confirmed | Continuous polyline lookahead + image-time odom compensation |
| Model semantic proof | Open risk | Verify units/frame/dt against model/training configuration and board Golden data |
| Supervisor API | Confirmed for V0 | Standard enable/reset/estop/safety interfaces; handle activity disables VLA and requires explicit re-enable |
| Runtime extraction boundary | Host implementation complete | VLA-owned persistent five-model Engine, history, tokenizer cache, assets, factory and AArch64 link probe pass; target-board Golden and endurance remain open |
| Lite3 visual simulation | Source complete; Linux runtime NOT RUN | Build pinned `rl_sar v3.2.0`, then pass G0-G5 camera, odom, locomotion and Mock closed-loop gates |

## 15. References

- `Harness/research/PRD.md`
- `Harness/research/research-results.md`
- `Harness/project/vla-development-roadmap.md`
- `Harness/project/robottrack-runtime-engine-plan.md`
- `docs/MiniCPM_RobotTrack_RKROS部署方案.md`
- `docs/轨迹控制运动补偿_开发准备.md`
- `rkros_ws/src/*/README.md`
