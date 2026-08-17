# Harness 工作流使用说明（VS Code + Codex）

> 用途：将 `create-harness-vibe-coding` 工作流应用到一个新的或已有的软件项目。  
> 适用环境：Windows / Linux / WSL、VS Code、Codex 扩展、Git。  
> 当前参考源码：`D:\rk_learning\harness_vibecoding\create-harness-vibe-coding`。  
> 当前本地参考版本：`0.8.19`。安装和升级时，以工作流源码中的 `README-CN.md` 为最终依据。

---

## 1. Harness 是什么

Harness 是安装在项目仓库中的 AI 开发流程框架，不是模型，也不是单个 Agent。

它负责约束和记录下面这条工作链路：

```text
任务输入
  ↓
目标、范围和验收条件
  ↓
代码库调查与方案设计
  ↓
任务拆分与 Agent 分工
  ↓
受控的代码修改
  ↓
编译、测试、Review 和验证
  ↓
任务进度、证据和经验沉淀
```

它主要解决以下问题：

- 长任务中上下文逐渐丢失；
- 没有明确完成标准就开始编码；
- 修改范围失控；
- 实现者自己证明自己正确；
- 编译、测试或 Review 被跳过；
- 换对话后需要重新解释全部背景；
- 任务结束后没有留下可复用的证据和经验。

---

## 2. 最重要的结论

### 2.1 不需要把整个工作流源码复制进业务仓库

推荐结构：

```text
D:\rk_learning\
├── harness_vibecoding\
│   └── create-harness-vibe-coding\   # 工作流安装器源码，保留一份即可
│
└── Harness工作流使用说明_VSCode_Codex.md

D:\project\
└── next-project\                     # 下一个业务项目
```

业务项目通过安装器生成项目级 Harness：

```text
next-project/
├── AGENTS.md
├── CLAUDE.md
├── Harness/
├── .codex/
└── 其他项目文件
```

不要把完整的 `create-harness-vibe-coding` 源码目录嵌套复制到每个业务仓库中，否则会引入：

- 无关的模板、测试和 benchmark；
- 嵌套 Git 仓库风险；
- 不必要的文件和依赖；
- 后续升级来源不清晰。

### 2.2 可以只把本说明复制到新项目

可以将本文件复制到目标项目根目录，并改名为：

```text
AI_WORKFLOW_START_HERE.md
```

然后要求 Codex 先阅读它。

这份说明能指导 Codex 完成安装和启动，但 Harness 真正生效仍然需要：

1. 在目标项目生成 `AGENTS.md`、`CLAUDE.md` 和 `Harness/`；
2. 执行严格校验；
3. 安装后重新开启 Codex 对话，让新会话重新发现项目规则和 Skills。

仅把本说明或安装器源码放进目录，不等于 Harness 已经生效。

---

## 3. 使用前准备

确认以下条件：

```text
[ ] 已经获得任务描述、Issue 或负责人要求
[ ] 已经 clone 或创建目标项目
[ ] 使用 VS Code 打开的是目标项目根目录
[ ] 当前目录是正确的 Git 仓库
[ ] Node.js 版本不低于 18
[ ] Codex 扩展可以访问当前工作区
```

检查命令：

```powershell
node --version
git status -sb
git remote -v
```

已有项目建议先创建开发分支：

```powershell
git fetch origin
git switch -c feature/<任务名称>
```

如果远端已经存在该分支：

```powershell
git fetch origin
git switch --track origin/feature/<任务名称>
```

---

## 4. 交给 Codex 的快速启动指令

使用 VS Code 打开目标项目根目录，新建 Codex 对话，然后粘贴：

```text
请先阅读当前项目根目录的 AI_WORKFLOW_START_HERE.md。

然后检查当前项目是否已经安装 Harness：

1. 如果没有 Harness/，按照说明为当前项目安装项目级 Harness。
2. 如果已经有 Harness/ 和 Harness/scripts/wf-update-check.mjs，
   不要重复安装，只检查状态和版本。
3. 如果 Harness/ 存在但缺少更新脚本，按照安全恢复流程补齐。
4. 保留当前仓库已有文件，冲突时默认 skip，不覆盖用户文件。
5. 不进行全局安装。
6. 安装或恢复后执行严格校验。
7. 直接执行安全、可逆的步骤；只有语义冲突或可能覆盖用户内容时再询问我。
8. 最后汇报执行命令、新增文件、跳过文件、冲突和校验结果。
```

如果本说明没有复制到项目中，可以直接告诉 Codex：

```text
请完整读取：
D:\rk_learning\Harness工作流使用说明_VSCode_Codex.md

并按照该说明为当前 VS Code 工作区安装和启用项目级 Harness。
```

---

## 5. Harness 安装路径

### 5.1 已有项目

绝大多数工作任务都属于这种情况：代码仓库已经存在，现在要开发新功能或修复问题。

在目标项目根目录执行：

```powershell
npx create-harness-vibe-coding@latest <项目名> . -y --on-conflict skip --json
node Harness/scripts/validate-harness.mjs --strict
```

示例：

```powershell
cd D:\project\device-manager
npx create-harness-vibe-coding@latest device-manager . -y --on-conflict skip --json
node Harness/scripts/validate-harness.mjs --strict
```

参数含义：

| 参数 | 含义 |
|---|---|
| `device-manager` | 项目名称 |
| `.` | 安装到当前项目根目录 |
| `-y` | 使用非交互模式 |
| `--on-conflict skip` | 遇到已有文件时跳过，避免覆盖 |
| `--json` | 输出机器可读结果，便于 Agent 判断 |
| `--strict` | 对安装结果执行严格校验 |

### 5.2 全新项目

当项目目录还不存在时：

```powershell
npx create-harness-vibe-coding@latest <项目名> -y
```

示例：

```powershell
cd D:\project
npx create-harness-vibe-coding@latest new-device-tool -y
code D:\project\new-device-tool
```

### 5.3 已经安装 Harness

如果下面的文件存在：

```text
Harness/scripts/wf-update-check.mjs
```

不要重复安装，执行：

```powershell
node Harness/scripts/wf-update-check.mjs --json
node Harness/scripts/validate-harness.mjs --strict
```

需要应用更新时，在 Codex 中使用：

```text
$wf-update
```

### 5.4 Harness 目录存在，但缺少更新脚本

执行安全恢复：

```powershell
npx create-harness-vibe-coding@latest <项目名> . -y --on-conflict skip --json
node Harness/scripts/wf-update-check.mjs --json
node Harness/scripts/validate-harness.mjs --strict
```

---

## 6. 网络不通时怎么处理

如果 `npx` 长时间卡住或报连接超时，不要无限重试。

先让 Codex 检查：

```powershell
npm config get registry
npm config get proxy
npm config get https-proxy
```

交给 Codex 的指令：

```text
npx 安装出现网络超时。

请先只读检查：
1. npm registry；
2. npm proxy 和 https-proxy；
3. Node.js 与 npm 版本；
4. 当前项目是否已经部分生成 Harness 文件。

不要反复执行长时间超时的下载。
本地工作流源码位于：
D:\rk_learning\harness_vibecoding\create-harness-vibe-coding

请根据本地 README-CN.md 和 package.json 判断安全的本地安装方式。
如果本地源码缺少依赖，明确列出缺少内容和最小安装命令。
```

本地源码当前需要 Node.js 依赖。不要在没有确认依赖完整的情况下，直接假设运行 `bin/create-harness-vibe-coding.js` 一定成功。

---

## 7. 安装后让 Codex 重新加载

安装成功后，推荐：

1. 保持 VS Code 打开目标项目根目录；
2. 新建一个 Codex 对话；
3. 让新对话检查 Harness；
4. 再启动实际任务。

新对话中输入：

```text
请读取当前仓库的 AGENTS.md 和 CLAUDE.md。

检查：
1. Harness 是否已经生效；
2. 严格校验是否通过；
3. 当前是否存在活动任务；
4. 当前 Codex 是否能够发现 wf 相关 Skills。

当前只检查，不修改业务代码。
```

查看命令帮助：

```text
$wf-help
```

如果 `$wf-help` 没有被直接识别：

```text
/skills
```

然后选择 `wf-help`。

---

## 8. 什么任务需要使用 `$wf`

### 8.1 直接模式：不使用 `$wf`

适合：

- 查看一个文件；
- 解释一段代码；
- 查询 Git 状态；
- 生成一条 Git 命令；
- 一处明确的文字修改；
- 简单、低风险、单步骤任务。

示例：

```text
帮我解释 src/device_manager.cpp 中 reconnect() 的调用关系，只读分析。
```

### 8.2 标准工作流：使用 `$wf`

适合：

- 新功能开发；
- Bug 修复；
- 多文件修改；
- 模块迁移；
- 架构或接口变化；
- 需要编译、测试、板端验证；
- 任务可能跨多个对话；
- 需要形成完整提交证据。

示例：

```text
$wf 为当前设备管理服务增加断线自动重连功能。
```

### 8.3 最大并行：使用 `$wf-max`

只适合可以明确拆成互不冲突写入范围的大任务，例如：

```text
Agent A：Python 转换工具
Agent B：C++ Runtime
Agent C：测试脚本
Agent D：文档
Agent E：只读 Review
```

不应该因为任务“看起来复杂”就默认使用 `$wf-max`。

如果多个 Agent 会修改同一文件或同一接口，应当串行执行。

---

## 9. 新任务的推荐输入模板

拿到负责人给出的任务后，在 Codex 中输入：

```text
$wf <粘贴负责人给出的原始任务>

这是一个新的项目任务。

请先完成只读调查：
1. 理解仓库结构和当前实现；
2. 找到相关入口、调用链、配置、测试和已有参考；
3. 区分代码事实、推断和未知信息；
4. 整理目标、非目标、约束和可验证验收条件；
5. 列出必须由我决定的问题；
6. 评估任务属于 WF-Light、WF-Standard 还是 WF-Full。

当前没有确认实现方案，不要根据想象直接修改代码。
如果缺失信息不影响只读调查，先继续调查；
只有会改变目标、接口、兼容性、安全性或最终行为的问题才询问我。
```

这个模板适用于：

- 模型适配；
- Linux/RTOS 开发；
- C/C++/Python 工具；
- 驱动与 BSP；
- 性能优化；
- 测试框架；
- 文档和发布流程；
- 客户问题排查。

---

## 10. 示例：设备断线自动重连

负责人原始任务：

```text
设备掉线后程序无法恢复，需要支持自动重连，不能每次人工重启服务。
```

启动：

```text
$wf 当前项目需要支持设备断线自动重连。

负责人原始要求：
“设备掉线后程序无法恢复，需要支持自动重连，不能每次人工重启服务。”

请先调查当前连接、断线检测、资源释放、线程、状态机和测试方式。
先输出代码事实、影响范围、候选方案和需要我决定的问题，不要直接改代码。
```

调查后可能需要决定：

```text
1. 无限重试还是限制次数？
2. 重连采用固定间隔还是指数退避？
3. 是否允许修改公共 API？
4. shutdown 是否必须立即打断重连等待？
5. 如何进行不依赖硬件的测试？
6. 是否必须进行板端断线恢复测试？
```

用户确认：

```text
我的决定：

1. 服务运行期间无限重试。
2. 使用1、2、4、8、16、30秒指数退避，最大30秒。
3. shutdown必须立即停止重连。
4. 不修改现有公共API。
5. 保留原有设备参数。
6. 必须有不依赖实机的状态机测试。
7. 最后进行一次板端断开和恢复验证。

继续当前Harness任务。
```

期望形成的验收条件：

```text
AC-01：设备断开后进入重连等待状态
AC-02：重试间隔符合1/2/4/8/16/30秒
AC-03：重连成功后退避计数清零
AC-04：shutdown可以终止重连等待
AC-05：现有公共API不变
AC-06：原有正常连接流程回归通过
AC-07：模拟断线测试通过
AC-08：板端断开恢复测试通过
```

进入实现：

```text
继续当前Harness任务。

按照已经确认的验收条件完成：
1. 实现方案；
2. 编码；
3. 单元测试或模拟测试；
4. 编译验证；
5. 独立代码Review；
6. 更新任务证据。

不要擅自修改验收条件。
如果实现必须改变需求、公共接口或兼容性，停止并说明原因。
```

---

## 11. 中断、换电脑或换对话后恢复

重新打开项目并新建 Codex 对话，输入：

```text
继续当前Harness任务。

请从以下项目文件恢复：
1. AGENTS.md；
2. CLAUDE.md；
3. Harness/PROGRESS.md；
4. 当前活动任务的 STATE、PLAN、PROGRESS 和 EVIDENCE。

先告诉我：
- 当前任务是什么；
- 已完成什么；
- 还缺什么；
- 当前阻塞是什么；
- 最近一次有效验证是什么。

恢复后从未完成步骤继续，不要重复执行已经有有效证据的步骤。
```

换电脑时，应先同步业务分支和已经允许提交到仓库的 Harness 状态：

```powershell
git fetch origin
git switch <工作分支>
git pull --ff-only
```

注意：如果 `Harness/tasks/` 被设置为本地数据且未提交，另一台电脑无法通过 Git 恢复这部分状态。

---

## 12. 测试与板端验证

需要硬件验证时，补充真实环境：

```text
继续当前Harness任务，进入板端验证。

测试环境：
- 主机系统：
- 芯片/板型：
- 固件版本：
- Runtime/SDK版本：
- 连接方式：
- 测试命令：
- 预期结果：

请记录实际执行命令、关键输出、结果和剩余风险。
不要用“命令能够运行”替代功能正确性验证。
```

如果硬件暂时不可用：

```text
已完成的软件验证应保留为通过；
依赖硬件的验收项必须标记为待验证；
不能因为部分测试通过就把整个任务标记为完成。
```

---

## 13. 提交前 Review

普通 `$wf` 已包含基本 Review。重要任务可以额外执行：

```text
$wf-review 重点检查：
1. 功能正确性；
2. 错误路径和资源释放；
3. 线程、进程、中断或多核竞态；
4. 接口与配置兼容性；
5. 测试是否真正覆盖验收条件；
6. 是否存在无关修改、临时日志或调试脚本；
7. 文档与实际代码是否一致。
```

准备提交材料：

```text
根据当前任务的代码变更和验证证据，整理：
1. Conventional Commits格式的commit message；
2. GitLab/GitHub合并申请标题；
3. 合并申请说明；
4. 测试环境、步骤和结果；
5. 兼容性、已知限制和剩余风险。

先输出给我检查，不要直接commit或push。
```

---

## 14. Git 中如何管理 Harness 文件

Harness 是 repo-local 工作契约，理论上适合随项目版本管理，但公司仓库是否接受这些文件需要遵守团队规则。

第一次安装后先检查：

```powershell
git status --short
git diff --stat
```

推荐把工作流基础设施和业务功能分成不同提交：

```text
提交1：chore: add project AI development harness
提交2：feat: implement <业务功能>
```

如果团队不允许将 AI 工作流文件提交到主仓库：

- 不要偷偷混入业务 MR；
- 与团队约定保留方式；
- 可以在个人分支或独立实验仓库试用；
- 需要跨电脑恢复时，另外同步任务状态；
- 不要随意修改共享 `.gitignore` 影响其他开发者。

---

## 15. 任务结束后的经验沉淀

任务完成后：

```text
$wf-learn 总结这次任务中可复用的：
1. 代码库事实；
2. 环境和版本要求；
3. 常见失败原因；
4. 有效诊断命令；
5. 验证方法；
6. Review检查项。

不要保存密码、Token、私钥、完整原始日志或已经证明无效的临时猜测。
```

经验沉淀应该保存稳定事实，不是简单复制完整聊天记录。

---

## 16. 常用命令速查

| 场景 | Codex 输入 |
|---|---|
| 查看工作流帮助 | `$wf-help` |
| 启动完整任务 | `$wf <任务>` |
| 高并行、写入范围互斥 | `$wf-max <任务>` |
| 独立评审 | `$wf-review <重点>` |
| 沉淀经验 | `$wf-learn <内容>` |
| 更新 Harness | `$wf-update` |
| README/文档专项 | `$wf-readme <任务>` |
| 浏览器验证 | `$wf-browser <任务>` |
| 简单问答、Git命令 | 不使用 `$wf` |

如果 `$wf-*` 没有被直接识别：

```text
/skills
```

然后选择对应的 `wf-*` Skill。

---

## 17. 常见误区

### 误区1：把安装器源码复制进项目就算启用

错误。必须生成项目级 `AGENTS.md`、`CLAUDE.md`、`Harness/` 等文件并完成校验。

### 误区2：所有任务都使用 `$wf-max`

错误。多数任务使用普通 `$wf`。只有写入范围互不冲突时才并行。

### 误区3：创建很多文档就代表流程严谨

错误。文档必须能约束实现、对应验收条件，并且与代码事实一致。

### 误区4：同一个 Codex 对话必须坚持到任务结束

错误。长任务应该依靠 `Harness/PROGRESS.md` 和任务状态跨对话恢复。

### 误区5：编译通过就代表任务完成

错误。还需要功能验证、验收条件映射、Review 和必要的运行环境测试。

### 误区6：多 Agent 一定更强

错误。多 Agent 的价值是上下文隔离、独立评审和安全并行，也会增加沟通与合并成本。

### 误区7：Harness 会替用户决定产品需求

错误。涉及目标、接口、兼容性、安全性和最终行为的关键决策仍然由用户负责。

---

## 18. 一页式日常流程

以后拿到新任务时，只需按照下面执行：

```text
1. clone项目并创建开发分支
2. VS Code打开项目根目录
3. 将本说明复制为AI_WORKFLOW_START_HERE.md（可选）
4. 让Codex读取说明并安装/检查项目级Harness
5. 运行严格校验
6. 新建Codex对话
7. 使用$wf提交负责人原始任务
8. 先调查，再确认目标、边界和验收条件
9. 实现、编译、测试和运行验证
10. 独立Review并清理临时内容
11. 整理commit和MR材料
12. $wf-learn沉淀稳定经验
```

最短启动指令：

```text
请读取AI_WORKFLOW_START_HERE.md，检查并启用当前项目的Harness。
完成严格校验后，不要立刻修改业务代码，等待我提供原始任务。
```

