# machine-dog-vla - Research Results

> **Purpose**: Record final research results and decisions. Use [README.md](README.md) for process, tools, queries, and research-agent rules.
> **Principle**: Each candidate has a clear Purpose / Strength / Weakness / Decision.

---

## Research Date

2026-08-13

## Research Goal

为 VLA 输出的低频局部轨迹（约 3Hz，8 点 `[x,y,yaw]`）选择到 `/cmd_vel` 的轨迹跟踪方案，V0 阶段不依赖 TF/SLAM/Nav2。

---

## Candidate References

### 1) Nav2 控制器（Regulated Pure Pursuit / DWB / ControllerBT）

- **What it is**: ROS2 navigation2 自带的局部控制器，输出速度指令。
- **Source Type**: OFFICIAL_DOCS
- **Checked Date**: 2026-08-13
- **Strengths**: 成熟、文档全、支持闭环路径跟踪。
- **Weaknesses**: 与 20Hz 全局路径、代价地图和 TF 绑定，VLA 只有 3Hz 局部轨迹，引入整套 Nav2 成本高、耦合重。
- **Decision**: REJECT（V0 不采用）
- **Link**: https://docs.nav2.org/

### 2) 自写轻量轨迹跟踪器（P1~P4 均速 + 死区/限幅/加速度/EMA/超时）

- **What it is**: 板端自定义节点，从最新 8 点轨迹快照估计 `vx/wz`，20~50Hz 发布受限 `cmd_vel_raw`。
- **Source Type**: OTHER（本项目设计，依据 MiniCPM_RobotTrack_RKROS部署方案）
- **Checked Date**: 2026-08-13
- **Strengths**: 无 TF/SLAM 依赖、逻辑透明、可直接按契约和限幅控制、便于安全停车。
- **Weaknesses**: 需要自己处理轨迹年龄、符号契约、NaN/越界和超时。
- **Decision**: ADOPT（V0 采用）
- **Link**: docs/MiniCPM_RobotTrack_RKROS部署方案.md 第 10 节

### 3) 同事提供的参考规划器

- **What it is**: 同事处可参考的轻量局部轨迹跟踪实现。
- **Source Type**: OTHER（待取得源码）
- **Checked Date**: 2026-08-13
- **Strengths**: 贴近本项目，可减少从零编写。
- **Weaknesses**: 尚未取得，坐标/单位契约需对齐。
- **Decision**: WATCH（取得后评估是否参考/替换）
- **Link**: 待同事提供

---

## Final Decision

- **Architecture Style**: V0 采用板端自写轻量轨迹跟踪器，开环速度估计；不引入 Nav2/TF/SLAM。
- **Core References**: `docs/MiniCPM_RobotTrack_RKROS部署方案.md` 第 5、9、10、13 节；`rkros_demos` 控制链路。
- **Key Constraints**:
  - RKNN Context 同时只允许一个推理任务；推理约 3Hz，控制 20~50Hz。
  - `dt=0.1s`，`trajectory_frame=base_link`，控制器忽略 point[0]，从索引 1 使用。
  - `/cmd_vel → jetson2motion` 已对 `angular.z` 取反，控制侧按 ROS 左转为正发布，不再取反。
  - 首版 `linear.y=0`，只做纵向速度与偏航角速度。

---

## Not Adopted But Worth Watching

- odom 闭环轨迹跟踪（V2，需补齐 TF 与 odom frame 后评估）
- GUI 与 ASR 语音指令（接口预留，后续独立实现）
- Nav2 全局规划（仅当出现全局导航需求时再评估）
