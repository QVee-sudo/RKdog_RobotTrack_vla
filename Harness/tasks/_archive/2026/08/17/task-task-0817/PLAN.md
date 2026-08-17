# task-task-0817 - PLAN

## Mini PRD

### Goal

上机前把 `trajectory_controller` 的离散轨迹点选择改为连续折线投影、单调弧长进度和线段内前视插值，避免追逐已走过点和离散目标跳变。

### Scope

- `rkros_ws/src/trajectory_controller/**`
- `rkros_ws/src/robottrack_bringup/config/trajectory_controller.yaml`
- 当前任务胶囊及相关架构/进度说明

### Non-scope

- 不做 Hermite、Bezier、Spline 等曲线拟合。
- 不改 VLA 8 点 `[x,y,yaw]` 输出契约，不改 Nav2/Lite3 接口。
- 不宣称实机前视距离、速度或角速度参数已经标定完成。

### State/API contract

- 轨迹仍由 8 个预测点组成，控制核心将相邻点视为 7 条连续线段。
- 新轨迹以补偿后的当前机器人位置投影初始化进度，不默认从 P0 开始。
- 同一轨迹的弧长进度只增不减；目标弧长为 `min(progress + lookahead, total_length)`。
- 目标位于线段内部时线性插值，退化/非法轨迹或无法生成有限目标时停车。
- 前视距离由可调最小值、最大值、速度时间项计算；最终实机值保留待调。

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | 连续折线而非曲线拟合 | 解决选点缺陷，同时不引入切线、曲率和过冲约束 | 2026-08-17 |
| 2 | 投影进度单调，候选相同距离时选择较早进度 | 防止回退，并降低短路径自交时无依据的前跳 | 2026-08-17 |
| 3 | 动态前视保持参数化 | 当前 Golden 总长约 0.36m，固定 0.5m 会退化为追 P7；实机仍需调参 | 2026-08-17 |

## Acceptance and test plan

| ID | Criterion | RED/GREEN evidence | Status |
|----|-----------|--------------------|--------|
| AC-301 | 越过旧点后投影进度前进且后续调用永不回退 | strict + sanitizer `polyline_lookahead_test`: overshoot/monotonic cases | passed |
| AC-302 | 前视目标按弧长在线段内连续插值，非均匀点距和末端夹取正确 | strict + sanitizer `polyline_lookahead_test`: interpolation/nonuniform/end clamp | passed |
| AC-303 | 新轨迹以补偿后的当前位置投影初始化，不重新追 P0 | pure core replacement test + delayed-odom ROS behavior test | passed |
| AC-304 | 非有限、点数不足、全退化轨迹和非法前视参数 fail closed | strict + sanitizer `polyline_lookahead_test`: invalid cases | passed |
| AC-305 | 默认禁止倒车、安全时间门禁与完整 ROS 控制链保持不变 | behind-path nonnegative-speed behavior + full 5-package 30/30 regression | passed |

## Verification commands

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  test/polyline_lookahead_test.cpp src/polyline_lookahead.cpp -Iinclude

g++ -std=c++17 -fsanitize=address,undefined -fno-omit-frame-pointer \
  test/polyline_lookahead_test.cpp src/polyline_lookahead.cpp -Iinclude

colcon build --symlink-install --packages-select \
  robottrack_interfaces robottrack_runtime trajectory_controller command_supervisor robottrack_bringup
colcon test --packages-select \
  robottrack_interfaces robottrack_runtime trajectory_controller command_supervisor robottrack_bringup
colcon test-result --verbose
```

Coverage gate: AC-301 through AC-304 require executable pure-core tests; AC-305 requires the existing ROS integration suite. Target-board motion remains `NOT RUN`.

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| Future path segment near a self-intersection could attract projection | Enforce monotonic progress and deterministic earliest-progress tie break; keep local horizon short | open |
| Dynamic lookahead defaults are not hardware-tuned | Bound and expose all terms as ROS parameters; retain first-hardware validation gate | open |
| Independent review might find a missed geometry or ROS integration edge case | Reviewer and verifier both returned PASS; delayed-odom and no-reverse ROS behavior tests were added from review feedback | mitigated |

## Subagent Dispatch

| Task | Agent | Mode | Read set | Write set | Dependency | Output | Status |
|------|-------|------|----------|-----------|------------|--------|--------|
| AC-301～305 spec/code/test review | reviewer | read-only | task PLAN/PROGRESS, trajectory controller source/tests/config, bringup config, git diff and stated verification evidence | none | implementation + full regression | PASS; no high/critical findings; four low coverage/doc observations | Verified |
| Independent build and acceptance verification | verifier | read-only | controller/bringup source, configs, tests, ASCII staging, AC-301～305 | none | latest implementation and review-driven tests | PASS; 20/20 files matched, strict 4/4, sanitizer 4/4, contract 3/3, ROS 30/30 | Verified |
| Final acceptance reflection | reflector | read-only | task capsule, implementation, reviewer/verifier evidence | none | reviewer + verifier PASS | PASS; host-side acceptance closed, hardware risks retained | Verified |

Dispatch constraints: reviewer loads `.claude/agents/reviewer.md` and `.claude/rules/ecc/common.md`; it must not edit files, run destructive commands, trust the implementer summary as sole evidence, or inspect unrelated user changes.

## Subagent Synthesis

- Reviewer found no high or critical defects. Its delayed-odom and no-reverse
  coverage observations were accepted and converted into ROS behavior checks.
- The stale README clock claim was independently checked against
  `Jetson2Motion.cpp` and `rkros_vcam` and corrected.
- A suggested exact-zero assertion during a behind-path turn was rejected as a
  contract expansion: bounded forward deceleration is allowed; AC-305 forbids
  negative velocity. The verifier confirmed the corrected no-reverse test.
- Remaining self-intersection ambiguity and hardware tuning are explicitly open;
  neither invalidates the host-side acceptance criteria.
- Reflector returned PASS and confirmed that replacing the accidental exact-zero
  transient assertion with the actual nonnegative-velocity invariant was correct.
