# RKdog_RobotTrack_vla

面向 RK3588 + RK1828 与 Lite3 机械狗的视觉语言动作（VLA）开发工作区。项目将
MiniCPM-RobotTrack 的图像到局部轨迹推理接入 ROS 2 Humble，并通过连续折线前视、
里程计运动补偿和安全监督生成最终 `/cmd_vel`。

当前仓库已经形成六个 ROS 2 包：

| 包 | 作用 |
|---|---|
| `robottrack_interfaces` | 指令和固定 8 点轨迹消息契约 |
| `robottrack_runtime` | 图像、指令、Mock/RKNN Engine 与轨迹发布 |
| `trajectory_controller` | 里程计补偿和连续前视轨迹跟踪 |
| `command_supervisor` | 自动控制授权、遥控优先、急停和速度限幅 |
| `robottrack_bringup` | 配置、启动文件和跨包闭环测试 |
| `robottrack_sim` | Lite3 派生相机、仿真里程计、走廊场景和总启动文件 |

板端 RKNN 数值、长稳运行和 Lite3 实机运动仍属于待验证门禁，不能以主机测试替代。

## Development Commands

推荐在 Ubuntu 22.04 + ROS 2 Humble 中构建。首次安装和 Lite3 视觉仿真步骤见
[Lite3 视觉 VLA 仿真环境搭建手册](docs/Lite3视觉VLA仿真环境搭建.md)。

```bash
git clone https://github.com/QVee-sudo/RKdog_RobotTrack_vla.git
cd RKdog_RobotTrack_vla/rkros_ws

source /opt/ros/humble/setup.bash
# 构建仿真包前，还需先构建并 source rl_sar v3.2.0 underlay。
rosdep install --from-paths src --ignore-src -r -y \
  --skip-keys "rl_sar lite3_description"
colcon build --symlink-install
source install/setup.bash

colcon test --event-handlers console_direct+
colcon test-result --verbose
```

无硬件 Mock 链路：

```bash
source /opt/ros/humble/setup.bash
source rkros_ws/install/setup.bash
ros2 launch robottrack_bringup mock_vla.launch.py
```

`hardware_vla.launch.py` 只能在 RKNN、模型资产和 `rkros_vcam` 均已准备好的目标板环境中启动。

Lite3 仿真源码已放在 `rkros_ws/src/robottrack_sim`，Linux 拉取、构建和分阶段验证见
[仿真环境搭建手册](docs/Lite3视觉VLA仿真环境搭建.md)。当前 Windows 维护机只做静态检查，
没有安装 ROS/Gazebo，也不代表 G0～G5 动态验收已经通过。

## Git And Release Notes

- `main` 只保存通过当前阶段验收的稳定版本。
- 日常开发使用 `feature/*`；每个提交只覆盖一个可回滚的逻辑边界。
- ROS 生成目录、模型、RKNN、weight、rosbag 和本地仿真证据不进入 Git。
- 模型通过 `model/README.md`、SHA256 清单和外部下载源复现。
- 第三方 `rl_sar` 保持独立仓库和固定版本，不复制进本仓库。
- Windows 与 Linux 文本换行由 `.gitattributes` 统一管理。

详细架构见 [Harness/project/architecture.md](Harness/project/architecture.md)，当前任务和验证状态见
[Harness/PROGRESS.md](Harness/PROGRESS.md)。

## Harness

The agentic engineering harness lives in `Harness/`.

The default user workflow is ordinary conversation. Agents maintain active-task state and verification evidence in Harness in the background when work is multi-step or spans turns; users do not need to issue Harness commands. Read-only questions and small single-step changes stay in direct mode without task-capsule overhead. Explicit WF commands are reserved for workflows the user intentionally activates.

- Normal agent sessions start from `CLAUDE.md`.
- Use `Harness/specs/guides/SETUP.md` only for install/bootstrap guidance, migration, upgrade decisions, or explicit setup requests.
- Use `Harness/README.md` as the Harness workflow router when a routed task needs it.
- Load memory and resource registrations from `Harness/MEMORY.md` only when routed.
- Track active work in `Harness/PROGRESS.md` and `Harness/tasks/<task-id>/PROGRESS.md`.
- Use `/wf-update` or `$wf-update` for Harness upgrades; the agent should report version, changed files, validation results, and release highlights from update metadata.
- Use `Harness/specs/workflows/WF.md` only when the user explicitly invokes a WF command such as `/wf` or `/wf-max`; complex work may still use direct planning, tests, and subagents without entering WF.
  - Claude Code: invoke the `wf` skill with `/wf`.
  - Codex: invoke the `wf` skill with `$wf` or `/skills`.
- Use `Harness/specs/runtime/subagents.md` when coordinating multiple agents.

Tool discovery files stay at the repository root:

- Claude Code: `.claude/settings.json`, `.claude/agents/`, and `.claude/skills/`.
- Codex: `.agents/skills/` for repo skills and `.codex/` for config placeholders. The bundled update reminder uses a startup-only hook; avoid turn-by-turn runtime hooks unless `/wf-auto` explicitly opts into a bounded tick hook.
