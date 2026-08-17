# Agent搭建

## 概念

- agent：底层模型、工具集、提示词、运行策略、上下文状态的集合。(员工)

- skill：给 agent 使用的一份专项能力说明书 / 操作手册 / 领域知识包。(员工手册)



## 工作流设计

## Agent架构

### 工作流分析

日常工作中，整体的工作流如下所示：

```
                         +----------------------+
                         |      Copilot 主控     |
                         |  工作流编排 / 上下文管理 |
                         +----------+-----------+
                                    |
              +---------------------+---------------------+
              |                                           |
              v                                           v
   +-----------------------+                   +-----------------------+
   |    软件开发工作流       |                   |    客户问题处理工作流   |
   +-----------+-----------+                   +-----------+-----------+
               |                                           |
               v                                           v
   +---------------------------+               +-----------------------+
   | 需求 -> 方案 -> 设计 -> 编码 |               | 搜集 -> 复现 -> 分析    |
   | -> 测试 -> review ->提交   |                | -> 调试 -> 验证 ->总结  |
   +-----------+---------------+               +-----------+-----------+
               |                                           |
               v                                           v
   +-----------------------+                   +-----------------------+
   |   阶段产物 / 验收记录    |                   |   问题报告 / 复盘记录    |
   +-----------------------+                   +-----------------------+
```

研发工作的工作环节以及每个环节的产物如下所示：

```
[输入]
  |
  |-- 需求描述 / issue / 客户定制需求
  v
+-----------------------------+
| Requirement Analyst Agent   |
+-----------------------------+
  |
  |-- 产物：需求分析
  |   - 背景
  |   - 目标
  |   - 非目标
  |   - 输入输出
  |   - 约束
  |   - 验收标准
  v
+-----------------------------+
| Solution Research Agent     |
+-----------------------------+
  |
  |-- 产物：方案设计
  |   - 相关模块
  |   - 调用链
  |   - 方案 A/B
  |   - 风险
  |   - 影响范围
  v
+-----------------------------+
| Software Design Agent       |
+-----------------------------+
  |
  |-- 产物：软件设计
  |   - 软件架构设计
  |   - 目录结构设计
  |   - 数据结构设计
  |   - 函数接口设计
  |   - 单元测试接口设计
  |   - 运维接口设计
  v
+-----------------------------+
| Coding Agent                |
+-----------------------------+
  |
  |-- 产物：代码变更
  |   - usage document
  |   - source
  |   - config
  |   - test hook
  |   - log
  v
+-----------------------------+
| Test Agent                  |
+-----------------------------+
  |
  |-- 产物：测试记录
  |   - 编译结果
  |   - 板端测试
  |   - 异常路径
  |   - 回归项
  v
+-----------------------------+
| Code Review Agent           |
+-----------------------------+
  |
  |-- 产物：review checklist
  |   - bug risk
  |   - race/cache/irq risk
  |   - resource leak
  |   - compatibility
  v
+-----------------------------+
| Commit Agent                |
+-----------------------------+
  |
  |-- 产物：提交内容
  |   - commit message
  |   - MR description
  |   - test evidence
  v
[闭环完成]
```

问题排查的工作流如下所示：

```
[客户问题输入]
  |
  |-- 日志 / 现象 / 版本 / 硬件 / 操作步骤
  v
+-----------------------------+
| Issue Intake Agent          |
+-----------------------------+
  |
  |-- 产物：问题信息表
  |   - 客户环境
  |   - SDK 版本
  |   - 芯片/板型
  |   - 复现概率
  |   - 日志附件
  |   - 缺失信息
  v
+-----------------------------+
| Reproduction Agent          |
+-----------------------------+
  |
  |-- 产物：复现步骤
  |   - 固件版本
  |   - 配置项
  |   - 操作命令
  |   - 预期/实际现象
  v
+-----------------------------+
| Code Logic Analysis Agent   |
+-----------------------------+
  |
  |-- 产物：代码逻辑分析
  |   - 调用链
  |   - 状态流
  |   - 数据流
  |   - 可疑点
  v
+-----------------------------+
| Debug Tool Agent            |
+-----------------------------+
  |
  |-- 产物：调试记录
  |   - fault 解析
  |   - map/addr2line
  |   - register
  |   - trace/log
  v
+-----------------------------+
| Fix / Workaround Agent      |
+-----------------------------+
  |
  |-- 产物：修复方案
  |   - root cause
  |   - workaround
  |   - patch
  |   - 影响范围
  v
+-----------------------------+
| Verification Agent          |
+-----------------------------+
  |
  |-- 产物：验证结论
  |   - 是否复现
  |   - 是否修复
  |   - 回归结果
  |   - 客户回复
  v
[客户问题闭环完成]
```



### agent划分

研发工作流中使用的Agent职责划分：

| Agent                       | 作用                                                         |
| --------------------------- | ------------------------------------------------------------ |
| `Orchestrator Agent`        | 主控，判断任务类型，推动闭环，如copilot。                    |
| `Requirement Analyst Agent` | 需求分析，生成需求输入和验收标准                             |
| `Solution Research Agent`   | 方案调研，查已有代码、芯片约束、接口设计                     |
| `Software Design Agent`     | 完成软件的总体设计、详细设计、接口设计、单元测试设计、运维命令设计 |
| `Coding Agent`              | 编码实现                                                     |
| `Test Agent`                | 功能测试、回归测试、测试记录                                 |
| `Code Review Agent`         | 代码检查，重点看风险                                         |

解决客户问题的工作流中的Agent职责划分：

| Agent                       | 作用                          |
| --------------------------- | ----------------------------- |
| `Issue Intake Agent`        | 客户问题信息搜集              |
| `Reproduction Agent`        | 复现步骤设计                  |
| `Code Logic Analysis Agent` | 调用链和代码逻辑分析          |
| `Debug Tool Agent`          | 调试工具使用和日志/fault 分析 |
| `Verification Agent`        | 修复验证和客户回复结论        |



```
AI Workflow for Rockchip Embedded Engineer
|
+-- Orchestrator Agent
|   |
|   +-- 判断当前任务类型
|   +-- 选择开发流或客户问题流
|   +-- 管理上下文、产物、检查点
|   +-- 推动任务闭环
|
+-- Development Workflow Agents
|   |
|   +-- Requirement Analyst Agent
|   |   |
|   |   +-- 澄清需求边界
|   |   +-- 提取输入/输出/约束
|   |   +-- 生成需求分析产物
|   |
|   +-- Solution Research Agent
|   |   |
|   |   +-- 查代码库已有实现
|   |   +-- 查芯片/BSP/RTOS/驱动约束
|   |   +-- 对比方案优缺点
|   |   +-- 生成方案设计产物
|   |
|   +-- Software Design Agent
|   |   |
|   |   +-- 权衡通用性、可移植性、性能、资源占用，输出软件总体设计、详细设计、接口设计、单元测试设计、运维命令设计
|   |   +-- 查芯片/BSP/RTOS/驱动约束
|   |   +-- 生成代码
|   |
|   +-- Coding Agent
|   |   |
|   |   +-- 修改代码
|   |   +-- 保持代码风格一致
|   |   +-- 补必要日志/接口/配置
|   |   +-- 输出使用文档
|   |
|   +-- Test Agent
|   |   |
|   |   +-- 设计功能测试用例
|   |   +-- 运行编译/单测/板端测试步骤
|   |   +-- 记录测试结果
|   |
|   +-- Code Review Agent
|   |   |
|   |   +-- 检查边界条件
|   |   +-- 检查并发/中断/cache/内存问题
|   |   +-- 检查兼容性和回归风险
|   |
|   +-- Commit Agent
|       |
|       +-- 整理 diff
|       +-- 生成 commit message
|       +-- 生成 MR/PR 描述
|
+-- Customer Issue Workflow Agents
    |
    +-- Issue Intake Agent
    |   |
    |   +-- 整理客户现象
    |   +-- 提取版本/硬件/复现条件
    |   +-- 判断缺失信息
    |
    +-- Reproduction Agent
    |   |
    |   +-- 设计复现路径
    |   +-- 整理命令/配置/固件版本
    |   +-- 输出复现记录
    |
    +-- Code Logic Analysis Agent
    |   |
    |   +-- 搜索调用链
    |   +-- 分析状态机/中断/线程/共享内存
    |   +-- 定位可疑逻辑
    |
    +-- Debug Tool Agent
    |   |
    |   +-- 指导 gdb / addr2line / objdump / map / log / trace
    |   +-- 分析 fault dump / backtrace / register
    |   +-- 生成调试步骤
    |
    +-- Verification Agent
        |
        +-- 验证修复
        +-- 检查是否覆盖客户场景
        +-- 输出结论和对外说明
```



### agent架构

基于工作流的分析，设计出的总体的agent/skill架构如下：

```
                         +================================+
                         |          Copilot System         |
                         |  model + tools + instructions   |
                         +===============+================+
                                         |
                                         v
                         +-------------------------------+
                         |       Orchestrator Agent       |
                         |  classify / plan / dispatch    |
                         +---------------+---------------+
                                         |
             +---------------------------+---------------------------+
             |                                                       |
             v                                                       v
+============================+                         +============================+
|   Development Workflow     |                         |  Customer Issue Workflow   |
+============================+                         +============================+
             |                                                       |
             v                                                       v
+----------------------------+                         +----------------------------+
| Requirement Analyst Agent  |                         | Issue Intake Agent         |
| Skill: requirement template|                         | Skill: customer intake     |
+-------------+--------------+                         +-------------+--------------+
              |                                                      |
              v                                                      v
+----------------------------+                         +----------------------------+
| Solution Research Agent    |                         | Reproduction Agent         |
| Skill: RK/RTOS/RPMsg       |                         | Skill: reproduce template  |
+-------------+--------------+                         +-------------+--------------+
              |                                                      |
+----------------------------+                                       |
| Software Design Agent      |                                       |
| Skill: Design agent        |                                       |
+-------------+--------------+                                       |
              v                                                      v
+----------------------------+                         +----------------------------+
| Coding Agent               |                         | Code Logic Analysis Agent  |
| Skill: embedded C style    |                         | Skill: call/data flow      |
+-------------+--------------+                         +-------------+--------------+
              |                                                      |
              v                                                      v
+----------------------------+                         +----------------------------+
| Test Agent                 |                         | Debug Tool Agent           |
| Skill: board test          |                         | Skill: fault/log/tool      |
+-------------+--------------+                         +-------------+--------------+
              |                                                      |
              v                                                      v
+----------------------------+                         +----------------------------+
| Code Review Agent          |                         | Fix / Workaround Agent     |
| Skill: review checklist    |                         | Skill: patch/workaround    |
+-------------+--------------+                         +-------------+--------------+
              |                                                      |
              v                                                      v
+----------------------------+                         +----------------------------+
| Commit Agent               |                         | Verification Agent         |
| Skill: commit/MR template  |                         | Skill: verification/RCA    |
+-------------+--------------+                         +-------------+--------------+
              |                                                      |
              v                                                      v
+----------------------------+                         +----------------------------+
| Deliverables               |                         | Deliverables               |
| requirement.md             |                         | intake.md                  |
| solution.md                |                         | reproduction.md            |
| patch                      |                         | root_cause.md              |
| test_report.md             |                         | fix.patch                  |
| review.md                  |                         | verification.md            |
| commit_message.md          |                         | customer_reply.md          |
+----------------------------+                         +----------------------------+
```



## Skill分析

接下来分析如果agent要能完成工作，需要具备的skill：

### 通用skill

- compile.skill

1、如何安装编译环境、如何选择板级配置、如何单独编译

- burn.skill

1、如何在设备上使用CLI进入烧写模式

2、如何单独烧写、如何完整烧写

- connect_device.skill

1、如何通过串口连接设备、如何通过ADB连接设备、要将控制设备的命令和设备的输出回显出来



### 开发skill

- Requirement Analyst Agent

Requirement_Analyst.skill：

  1、方法论：提供需求分析的步骤，如需要竞品调研、价值分析，分析需求的必要性。需求需要考虑客户、研发、测试、运维这些群体的需求。

  2、排版：需求分析需要涵盖的章节、输出文档类型

  3、可读性：结论在前、分析在后。字符图在前、描述在后。名词、缩写需要有解释。

- Solution Research Agent

Solution_Research.skill：

  1、方法论：需要调研2-3种成熟芯片的方案，列出自己的新方案。需要综合通用性、易用性、移植性、可维护性、CPU/内存/GPU等资源占用、用户体验等方面评估方案优缺点

  2、排版：方案调研需要涵盖的章节、输出的文档类型

  3、可读性：结论在前、分析在后。字符图在前、描述在后。名词、缩写需要有解释。

- Software Designe Agent

Software_Design.skill：

1、方法论：软件设计需要满足Requirement Analyst Agent、Solution Research Agent输出的需求分析文档和方案调研文档。软件设计需要满足目标系统(Linux/RTT/FreeRTOS)的编码规范。软件设计需要考虑兼容性、性能、资源占用、可维护性、逻辑清晰简练。需要输出软件总体设计、目录结构设计、状态机、调用流程、涉及跨线程跨进程交互时要输出泳道图、数据结构设计、函数接口设计、单元测试设计。

2、排版：软件设计文档需要涵盖的章节、输出文档的类型

3、可读性：结论在前、分析在后。字符图在前、描述在后。名词、缩写需要有解释。

- Coding Agent

RTT_Coding.skill：

  1、业务目标：需要满足Software Designe Agent的软件设计，同时自检是否满足Requirement_Analyst.skill输出的需求分析和Solution Research Agent输出的方案设计。

  2、编码规范：需要遵循RT-Thread编码规范

  3、编码注意事项：需要考虑中断上下文、缓存一致性、入参合法性检查、调试日志分等级输出、资源释放

  4、可验收要求：具备cli可以触发单元测试，用于验收

  5、文档要求：编码完成后，需要将代码中doxygen格式的注释导出doxygen文档。同时需要将代码如何配置编译宏、如何使用测试代码、如何使用cli这些信息输出一份使用教程。

Linux_Coding.skill：

- Test Agent

  1、方法论：需要基于需求分析、软件设计测试用例。测试用例涵盖正常功能测试、异常边界条件测试。需要输出测试用例文档和测试报告文档。测试用例文档要具备可操作性，阅读文档可即可完成测试。

  2、排版：测试用例和测试报告文档需要涵盖的章节、输出的文档类型

  3、可读性：需要涵盖测试项名称、测试目的、测试步骤、预期结果。名词、缩写需要有解释。

- Code Review Agent

待定

- Commit Agent

待定



## 验收产物

### 开发任务

AI工作流在完成任务后，需要输入以下产物，用于验收和检查：

```
feature_xxx/
|
+-- 01_requirement.md
+-- 02_solution.md
+-- 03_implementation_notes.md
+-- 04_test_case.md
+-- 04_test_report.md
+-- 05_feature_usage.md
+-- 06_code_review.md
+-- 07_commit_message.md
```

### 客户问题排查任务

```
issue_customer_xxx/
|
+-- 01_intake.md
+-- 02_reproduction.md
+-- 03_log_analysis.md
+-- 04_code_analysis.md
+-- 05_root_cause.md
+-- 06_fix_or_workaround.md
+-- 07_verification.md
+-- 08_customer_reply.md
```

