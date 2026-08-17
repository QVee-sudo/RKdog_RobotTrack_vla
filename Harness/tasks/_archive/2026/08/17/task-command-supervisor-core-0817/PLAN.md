# task-command-supervisor-core-0817 - PLAN

## Goal

实现并验证 command_supervisor 纯 C++ 安全核心：急停锁存、使能、人工/自动仲裁、看门狗、有限值检查和最终限幅

## Scope

Write set:
- `rkros_ws/src/command_supervisor/CMakeLists.txt`
- `rkros_ws/src/command_supervisor/package.xml`
- `rkros_ws/src/command_supervisor/include/command_supervisor/**`
- `rkros_ws/src/command_supervisor/src/supervisor_core.cpp`
- `rkros_ws/src/command_supervisor/test/**`
- `rkros_ws/src/command_supervisor/README.md`

Forbidden:
- ROS node/topic/service implementation until its external API is confirmed.
- `trajectory_controller/**`, `robottrack_runtime/**`, `robottrack_bringup/**`.
- Existing Lite3 transfer and `rkros_dog` code.
- Installing ROS2 or changing the WSL system environment.

Non-goals:

- No final `/cmd_vel` publisher in this task; this task produces the independently
  testable safety policy core used by that future ROS shell.
- No controller algorithm or model-runtime change.

## Decisions

| # | Decision | Reason | Date |
|---|----------|--------|------|
| 1 | Implement a standard C++17 core with no ROS dependency | Allows real compiler/test evidence before ROS2 environment is available and preserves the architecture core/adapter seam | 2026-08-17 |
| 2 | Caller supplies monotonic receive/evaluation time in seconds | Keeps clock policy in the ROS adapter while making timeout behavior deterministic in tests | 2026-08-17 |
| 3 | Priority is emergency stop > robot safety > global enable > manual selection > automatic selection | Matches the project safety boundary; a selected but invalid/stale manual source must not fall back to autonomous motion | 2026-08-17 |
| 4 | Emergency stop alone is latched; stale/invalid command faults recover only after a new valid command | PRD explicitly requires emergency-stop latching; latching routine watchdog expiry would require unnecessary operator resets | 2026-08-17 |
| 5 | First-test limits default to 0.10 m/s forward, 0 lateral, and 0.20 rad/s yaw; command timeout defaults to 0.20 s | Matches PRD motion limits and provides four missed periods at a 20 Hz controller rate before stopping | 2026-08-17 |

## Acceptance

| ID | Criterion | Evidence | Status |
|----|-----------|----------|--------|
| AC-001 | Disabled, unsafe or emergency-stop state always returns exact zero velocity | `fail_closed_defaults_and_disable`, `robot_unsafe_overrides_motion`, emergency-stop test | complete |
| AC-002 | Emergency stop remains latched until explicit reset while robot safety is true | `emergency_stop_latches_and_resets_only_when_safe` | complete |
| AC-003 | Manual input has priority and stale/invalid manual input never falls back to auto | `manual_priority_and_no_unsafe_fallback` with fresh auto snapshot during stale manual selection | complete |
| AC-004 | Missing, stale, future-timestamp or non-finite selected commands return zero with an observable reason | missing/stale/future and non-finite tests | complete |
| AC-005 | Valid selected commands are clamped to configured final limits and lateral velocity is zero by default | `auto_command_clamps_to_final_limits` | complete |
| AC-006 | GCC C++17 build passes with `-Wall -Wextra -Werror -pedantic`, and all tests pass | WSL GCC 11: 8/8 pass; ASan/UBSan: 8/8 pass | complete |

## Risks

| Risk | Mitigation | Status |
|------|------------|--------|
| ROS service/topic API is not confirmed | Keep this task transport-independent; map API in a later ROS-shell task | controlled |
| Timeout or limits need board tuning | Keep values in validated Config and use conservative PRD defaults | controlled |
| Wall-clock jumps break freshness | Require monotonic caller-supplied time and reject future timestamps | controlled |
