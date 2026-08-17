# CodeGraph 使用说明（VS Code + Codex）

> 用途：在 Windows、VS Code 和 Codex 环境中安装 CodeGraph，为代码仓库建立本地知识图谱，并让 Codex 使用图谱分析代码结构、调用链和修改影响范围。  
> 当前验证版本：CodeGraph `1.5.0`。  
> 当前环境说明：PowerShell 的脚本执行策略禁止直接运行 `npm.ps1`，因此命令中统一使用 `npm.cmd`、`npx.cmd` 和 `codegraph.cmd`。

---

## 1. CodeGraph 是什么

CodeGraph 是本地代码分析和索引工具。

它会解析代码文件的语法树，把以下内容写入本地 SQLite 数据库：

- 文件结构；
- 函数、类、方法、类型和组件；
- 函数调用关系；
- import、include、继承和引用关系；
- 上下游依赖；
- 修改影响范围；
- 与变更相关的测试文件。

CodeGraph 可以通过两种方式使用：

```text
人工或脚本
  └── codegraph.cmd explore/query/callers/impact

Codex
  └── CodeGraph MCP → codegraph_explore
```

CodeGraph 不会替代：

- 源码阅读；
- 编译；
- 单元测试；
- 板端运行；
- 性能 Profile；
- 模型精度验证；
- 动态运行行为分析。

正确定位是：

> CodeGraph 负责快速找到相关代码、调用关系和影响范围；编译、测试和运行证据负责证明最终结论。

---

## 2. CodeGraph、Codex 和项目索引的关系

CodeGraph 的完整启用分为三个独立步骤：

```text
第一步：安装CodeGraph CLI
        ↓
第二步：把CodeGraph MCP配置到Codex
        ↓
第三步：给具体项目执行codegraph init
```

可以类比为：

```text
安装CodeGraph       = 安装数据库软件
配置Codex MCP       = 让Codex拥有数据库客户端
codegraph init      = 把某个项目解析并导入数据库
codegraph_explore   = Codex查询已经建立的项目数据库
```

因此：

- CLI 和 Codex MCP 只需要安装一次；
- 每个需要使用 CodeGraph 的项目都要单独执行一次 `codegraph init`；
- 未建立索引的项目不会向 Codex 暴露 CodeGraph 查询工具；
- CodeGraph 不会擅自扫描所有磁盘和所有 Git 仓库。

---

## 3. 当前电脑上的安装状态

已经完成：

```text
[x] CodeGraph CLI 1.5.0安装
[x] Codex全局MCP配置
[x] C:\Users\rockchip\.codex\config.toml更新
[x] C:\Users\rockchip\.codex\AGENTS.md创建
[x] CodeGraph匿名Telemetry关闭
```

安装输出中的以下内容说明配置成功：

```text
Codex CLI: Updated ~\.codex\config.toml
Codex CLI: Created ~\.codex\AGENTS.md
Telemetry: disabled
```

尚需针对具体项目执行：

```text
codegraph.cmd init
```

安装 CodeGraph 后已经打开的 Codex 对话不会自动获得新的 MCP 工具，需要重新启动 VS Code 并新建对话。

---

## 4. 全新电脑上的安装方法

### 4.1 检查 Node.js

```powershell
node --version
npm.cmd --version
```

CodeGraph 1.5.0要求 Node.js：

```text
>= 20
< 25
```

### 4.2 安装 CodeGraph

安装固定版本：

```powershell
npm.cmd install -g @colbymchenry/codegraph@1.5.0
```

检查：

```powershell
codegraph.cmd version
codegraph.cmd help
```

### 4.3 为什么使用 `.cmd`

如果直接执行：

```powershell
npm install ...
```

出现：

```text
无法加载文件 npm.ps1
在此系统上禁止运行脚本
```

说明 PowerShell 优先调用了 `npm.ps1`。不需要修改系统执行策略，改用：

```powershell
npm.cmd
npx.cmd
codegraph.cmd
```

### 4.4 不需要为了提示升级 npm

下面只是通知，不是错误：

```text
New major version of npm available
```

当前 npm 能正常安装 CodeGraph 时，不需要立即升级。

如果确实需要升级，使用：

```powershell
npm.cmd install -g npm@<版本>
```

---

## 5. 把 CodeGraph 接入 Codex

### 5.1 先预览配置

```powershell
codegraph.cmd install --print-config codex
```

预期输出类似：

```toml
[mcp_servers.codegraph]
command = "codegraph"
args = ["serve", "--mcp"]
```

### 5.2 正式安装 Codex MCP

```powershell
codegraph.cmd install --target=codex --location=global --yes
```

CodeGraph 1.5.0会更新：

```text
C:\Users\rockchip\.codex\config.toml
C:\Users\rockchip\.codex\AGENTS.md
```

这个版本对 Codex 使用全局 MCP 配置，但只有存在 `.codegraph/` 的项目才真正启用查询。

### 5.3 关闭匿名 Telemetry

内部项目建议执行：

```powershell
codegraph.cmd telemetry off
codegraph.cmd telemetry status
```

预期：

```text
Telemetry: disabled
```

### 5.4 重新加载 Codex

完成安装后：

1. 完全关闭 VS Code；
2. 重新打开 VS Code；
3. 打开目标项目根目录；
4. 新建 Codex 对话。

已经存在的 Codex 对话通常不会动态加载刚加入的 MCP 服务。

---

## 6. 给项目建立索引

### 6.1 进入项目根目录

示例：

```powershell
cd D:\project\v1.0.5b10\rknn3-model-zoo
```

确认：

```powershell
git status -sb
```

### 6.2 初始化

```powershell
codegraph.cmd init
```

它会在项目根目录生成：

```text
.codegraph/
├── codegraph.db
├── .gitignore
└── 其他索引和运行文件
```

`.codegraph/.gitignore` 会忽略数据库及临时文件，避免它们进入 Git 提交。

### 6.3 检查状态

```powershell
codegraph.cmd status
```

重点检查：

- 索引是否成功；
- 文件数量是否合理；
- Symbol 和 Edge 数量是否大于零；
- SQLite Backend是否正常；
- Journal模式是否为 `wal`；
- 是否存在解析错误。

---

## 7. 命令行基本使用

### 7.1 首选：自然语言探索

```powershell
codegraph.cmd explore "这个项目的启动流程是什么"
```

指定模块：

```powershell
codegraph.cmd explore "MiniCPM_RobotTrack从main入口到模型推理和后处理的调用流程"
```

指定符号：

```powershell
codegraph.cmd explore "run_robot_track_sequence的输入、调用链和下游依赖"
```

`explore` 通常会返回：

- 相关符号源码；
- 文件和行号；
- 调用路径；
- 依赖关系；
- 修改影响范围。

### 7.2 搜索符号

```powershell
codegraph.cmd query run_robot_track_sequence
codegraph.cmd query RobotTrack
codegraph.cmd query siglip
```

输出 JSON：

```powershell
codegraph.cmd query run_robot_track_sequence --json
```

### 7.3 查看谁调用了函数

```powershell
codegraph.cmd callers run_robot_track_sequence
```

含义：

```text
调用者 → run_robot_track_sequence
```

### 7.4 查看函数调用了谁

```powershell
codegraph.cmd callees run_robot_track_sequence
```

含义：

```text
run_robot_track_sequence → 下游函数
```

### 7.5 分析修改影响范围

```powershell
codegraph.cmd impact run_robot_track_sequence --depth 3
```

适合在修改前确认：

- 哪些模块依赖该符号；
- 哪些入口可能受到影响；
- 是否影响其他 Example；
- 哪些测试需要回归。

### 7.6 查看文件结构

```powershell
codegraph.cmd files --max-depth 3
```

### 7.7 查找受影响测试

指定变更文件：

```powershell
codegraph.cmd affected src\device.cpp src\device_manager.cpp
```

从 Git diff读取文件：

```powershell
git diff --name-only | codegraph.cmd affected --stdin
```

---

## 8. 代码修改后的同步

CodeGraph启动后通常会通过文件监视器自动同步代码变化。

发现查询结果不是最新时：

```powershell
codegraph.cmd sync
```

需要完全重建时：

```powershell
codegraph.cmd index
```

使用原则：

```text
日常保存代码      → 通常自动同步
结果疑似过期      → codegraph sync
配置或索引异常    → codegraph index
首次给项目建图    → codegraph init
```

---

## 9. 在 Codex 中验证是否生效

重启 VS Code、打开已建立索引的项目并新建 Codex 对话，然后输入：

```text
请检查当前项目是否存在.codegraph索引，
并确认当前会话是否可以调用codegraph_explore。

当前只检查，不修改代码。
```

成功后可以输入：

```text
使用CodeGraph分析当前项目的程序入口、主要模块和完整调用链。

要求：
1. 列出关键文件和函数；
2. 区分CodeGraph确认的关系和仍需源码核对的推断；
3. 打开最关键的源码确认结论；
4. 当前只读分析。
```

如果 MCP 工具没有加载，但 CLI 可以使用：

```text
请执行：

codegraph.cmd explore "<需要分析的问题>"

然后基于CodeGraph输出继续分析。
```

---

## 10. 与 Harness 工作流结合

Harness 和 CodeGraph 并不冲突：

```text
Harness
  └── 管理目标、任务、验收、进度、Agent、Review和证据

CodeGraph
  └── 提供代码结构、调用链、依赖和影响范围
```

使用 Harness 启动任务时：

```text
$wf <负责人给出的原始任务>

当前项目已经建立CodeGraph索引。

在只读调查阶段：
1. 优先使用codegraph_explore理解项目结构、调用链和影响范围；
2. 对关键结论打开实际源码核对；
3. 区分图谱事实、源码事实、推断和未知信息；
4. 不要把静态图谱当作编译、测试或运行验证；
5. 将关键调用链和影响范围记录到任务证据。
```

推荐流程：

```text
Harness接收任务
  ↓
CodeGraph探索调用链和影响范围
  ↓
打开关键源码核对
  ↓
形成方案和验收标准
  ↓
实现代码
  ↓
编译、测试和运行验证
  ↓
CodeGraph复查影响范围
  ↓
独立Review与提交
```

---

## 11. Windows 和 WSL 的使用边界

不要让 Windows CodeGraph 和 WSL CodeGraph 同时操作同一个 `.codegraph/`。

例如同一项目：

```text
Windows：D:\project\v1.0.5b10
WSL：    /mnt/d/project/v1.0.5b10
```

SQLite锁和后台进程属于不同操作系统，共用索引可能出现：

- database locked；
- WAL模式失效；
- 后台进程锁冲突；
- 索引损坏或频繁重建。

当前推荐：

> VS Code和Codex运行在 Windows时，统一在 Windows PowerShell中安装和运行 CodeGraph。

如果确实需要两套索引，可让 Windows使用不同目录：

```powershell
$env:CODEGRAPH_DIR=".codegraph-win"
codegraph.cmd init
```

此时 Codex启动 CodeGraph MCP时也必须获得相同的环境变量。没有明确需要时，不建议同时维护 Windows和WSL两套索引。

---

## 12. 支持范围与限制

CodeGraph 1.5.0支持常见语言，包括：

- C：`.c`、`.h`
- C++：`.cpp`、`.hpp`、`.cc`
- Python：`.py`
- TypeScript/JavaScript
- Rust
- Go
- Java
- C#
- Swift、Kotlin等

需要注意：

- 静态调用关系不等于真实运行路径；
- 宏、条件编译和生成代码可能影响结果；
- 函数指针和复杂动态分发需要人工核对；
- C/C++混合仓库中的 `.h` 解析需要关注；
- 大量第三方代码和生成目录应排除；
- Git忽略的文件默认不会进入索引。

必要时在项目根目录创建 `codegraph.json`：

```json
{
  "exclude": [
    "third_party/",
    "generated/",
    "large_vendor_sdk/"
  ]
}
```

修改配置后执行：

```powershell
codegraph.cmd index
```

---

## 13. 常见问题

### 13.1 `codegraph` 命令不存在

检查：

```powershell
codegraph.cmd version
npm.cmd prefix -g
```

重新打开终端，使 PATH更新生效。

### 13.2 Codex 中没有 CodeGraph 工具

检查顺序：

```text
1. codegraph.cmd version
2. codegraph.cmd install --print-config codex
3. 检查C:\Users\rockchip\.codex\config.toml
4. 确认目标项目存在.codegraph/
5. codegraph.cmd status
6. 完全重启VS Code
7. 新建Codex对话
```

### 13.3 提示项目未初始化

在项目根目录执行：

```powershell
codegraph.cmd init
```

### 13.4 查询不到刚修改的代码

```powershell
codegraph.cmd sync
```

仍不正常：

```powershell
codegraph.cmd index
```

### 13.5 数据库被锁

检查：

```powershell
codegraph.cmd status
codegraph.cmd daemon
```

确认没有同时使用 Windows和WSL操作同一个索引。

遇到确认已经不存在的旧锁时：

```powershell
codegraph.cmd unlock
```

不要在正常索引进程仍运行时强制删除锁。

### 13.6 不想继续使用

移除某个项目的索引：

```powershell
codegraph.cmd uninit
```

从 Codex 等 Agent中卸载集成：

```powershell
codegraph.cmd uninstall
```

卸载前先确认目标范围，避免影响其他已经配置的 Agent。

---

## 14. 日常使用速查

| 目标 | 命令 |
|---|---|
| 查看版本 | `codegraph.cmd version` |
| 给项目首次建图 | `codegraph.cmd init` |
| 检查索引 | `codegraph.cmd status` |
| 自然语言探索 | `codegraph.cmd explore "问题"` |
| 搜索符号 | `codegraph.cmd query <符号>` |
| 查调用者 | `codegraph.cmd callers <符号>` |
| 查下游调用 | `codegraph.cmd callees <符号>` |
| 查影响范围 | `codegraph.cmd impact <符号> --depth 3` |
| 增量同步 | `codegraph.cmd sync` |
| 完全重建 | `codegraph.cmd index` |
| 查受影响测试 | `codegraph.cmd affected <文件>` |
| 查看Telemetry | `codegraph.cmd telemetry status` |

---

## 15. 一页式启用流程

新电脑只执行一次：

```powershell
npm.cmd install -g @colbymchenry/codegraph@1.5.0
codegraph.cmd version
codegraph.cmd install --print-config codex
codegraph.cmd install --target=codex --location=global --yes
codegraph.cmd telemetry off
```

然后完全重启 VS Code。

每个项目执行一次：

```powershell
cd <项目根目录>
codegraph.cmd init
codegraph.cmd status
codegraph.cmd explore "这个项目的入口和主要调用链是什么"
```

在新 Codex 对话中：

```text
请检查当前项目的CodeGraph索引状态，
确认是否可以调用codegraph_explore。

后续理解代码结构、调用链和影响范围时优先使用CodeGraph，
关键结论仍需结合实际源码、编译、测试和运行证据确认。
```

