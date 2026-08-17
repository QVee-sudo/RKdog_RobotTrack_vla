# 通用 AI 工具流提炼

> 目的：从 `D:\project\b12`（GPT-OSS-20B 适配）与 `D:\project\v1.0.5b10`（MiniCPM-RobotTrack 适配）两个空间中，抽出与具体模型无关、可复用的“AI 工具流”，并说明它们如何落到机器狗 VLA 工作空间。

## 1. 三个空间的定位

| 空间 | 定位 | 具体模型/任务 |
|---|---|---|
| `D:\project\b12` | GPT-OSS-20B 单 Block 适配 | LLM，`openai/gpt-oss-20b`，目标 RK3588 + RK1828 |
| `D:\project\v1.0.5b10` | MiniCPM-RobotTrack 适配 | 视觉-语言-轨迹模型 RobotTrack（机器狗 VLA 的前身） |
| `D:\project\rkros_check` | RKROS 校验与机器狗 VLA 落地 | MiniCPM-RobotTrack × RKROS 常驻部署 |

## 2. 共性（可复用）与项目特有

### 2.1 通用层：AI 开发工作流（已迁移）

这是两个项目里完全一致、且与模型无关的部分：

- `AI工作流/AI工作流.md`：Agent 搭建、研发/客户问题两条工作流、Skill 分析、验收产物定义。
- `AI工作流/ai开发工作流/`：
  - `agents/`：8 个角色定义（orchestrator / requirement / solution / design / coding / test / review / commit）。
  - `skills/`：14 个技能（compile、burn、connect-device、board-test、embedded-code-review、linux-coding、rtt-coding、requirement-analysis、software-design、solution-research、commit-material、rk-common、rk-markdown、quarterly-assessment）。
  - `prompts/`：3 个提示词（feature 启动、commit message、test report）。
  - `copilot-instructions.md`：Rockchip 嵌入式开发的强制委派规则与工程检查清单。
- `AI工作流/工具使用说明/`：CodeGraph、Harness、AI 工具启用与对话指南。

这些内容在两个源项目里文件一致（文件名与大小均相同），是真正的“通用工具流”。

### 2.2 项目特有（不迁移）

| 内容 | 所在项目 | 处理方式 | 说明 |
|---|---|---|---|
| GPT-OSS-20B 权重 | b12 `models/openai/gpt-oss-20b` | 不迁移 | 约 14GB，仅 LLM 任务使用 |
| gpt-oss 参考仓库 | b12 `reference/gpt-oss` | 不迁移 | LLM 专用 |
| gpt-oss-20b 单 Block 适配 | b12 `AI工作流/gpt-oss-20b单Block适配` | 不迁移 | LLM 专用移交/验收模板 |
| MiniCPM-Robot-main 仓库 | b10 `MiniCPM-Robot-main` | 按需引用 | VLA 需引用模型/Demo，不整库复制 |
| rknn3-model-zoo（含 MiniCPM_RobotTrack example） | b10 | 引用 | 代码以 GitLab 远端分支同步，不跨机复制 |
| rk1820_firmware / 固件更新说明 | b10 | 不迁移 | 硬件/固件专项 |
| rknn3-toolkit / runtime / model-zoo | 两项目 | 引用 | 版本基线不同，按 VLA 基线选定 |
| 各项目复盘/审查文档 | b10、b12 | 部分迁移 | MiniCPM-RobotTrack 复盘与代码审查已迁入 `docs/模型适配历史资料/` |
| SDK 资料（RKNN3 算子/部署 PDF 等） | b12 | 按需引用 | 文本类可复用，PDF 保留原处，路径见 `reference/README.md` |

## 3. 通用“阶段门”交付模板

`AI工作流.md` 定义的开发任务验收产物，是两个项目共同的产物结构：

```text
feature_xxx/
├── 01_requirement.md
├── 02_solution.md
├── 03_software_design.md
├── 04_implementation_notes.md
├── 05_test_case.md
├── 06_test_report.md
├── 07_code_review.md
└── 08_commit_message.md
```

VLA 的每个功能（runtime、controller、supervisor、bringup）都应产出这套交付物。

## 4. 落到 VLA 工作空间的映射

| 通用内容 | VLA 用法 |
|---|---|
| copilot-instructions.md | 作为编码、设计、审查的方法与检查清单；实际路由遵循根目录 `CLAUDE.md`，仅在用户显式要求时启用 agent 委派或 WF |
| rk-software-design / rk-solution-research | 设计 `robottrack_*` 节点与轨迹控制方案 |
| linux-coding | `robottrack_runtime`、`trajectory_controller`、`command_supervisor` 的 C++ 编码 |
| embedded-code-review | 并发、环形缓存、RKNN Context 单任务、资源释放等检查 |
| board-test / compile / connect-device / burn | RKNN 模型上板验证与性能测试 |
| rk-common / rk-markdown | 文档规范与通用约定 |
| 工具使用说明 | Ubuntu 端启用 CodeGraph / Harness，配合 AI 开发 |

## 5. 结论

两个模型适配项目共享的“通用层”只有一套：`AI工作流`（agents + skills + prompts + copilot 指令 + 工具说明）。模型权重、model-zoo、固件、SDK 大文件和项目复盘属于项目资产，按“引用 + 按需取用”处理，不整库复制进 VLA 空间。
