# MiniCPM-RobotTrack RKNN3 开发移交说明

> 用途：将当前已明确的任务目标、技术结论和下一步操作移交到 Ubuntu 22.04 开发机，使开发可以直接开始。
>
> 当前基线：RKNN3 SDK 1.0.5b10，RK3588 + RK1828，Linux。

## 1. 最终任务目标

在 `rknn3-model-zoo` 中新增 MiniCPM-RobotTrack example，复用官方 MiniCPM-RobotTrack 的模型、推理语义和离线样例，补充：

1. ONNX 导出；
2. RKNN3 转换；
3. RKNN3 量化；
4. RK3588 + RK1828 Linux 板端离线图片序列 Demo；
5. PyTorch、ONNX、RKNN3 之间的精度对比；
6. 板端耗时、内存和模型大小记录；
7. 完整 README 和可复现操作说明。

一句话目标：

> 输入官方连续图片样例和文本指令，在 RK3588 + RK1828 上运行 MiniCPM-RobotTrack，逐帧输出形状为 `[1, 8, 3]` 的 `[x, y, yaw]` 轨迹，并证明 RKNN3 相对官方 PyTorch 基准没有不可接受的转换误差。

## 2. 已确定的项目边界

### 2.1 必须完成

- Model Zoo example；
- 官方 PyTorch 参考输出；
- DINOv3、SigLIP、MiniCPM4/RobotTrack Policy 的 RKNN3 适配；
- 量化版本；
- 固定图片序列的板端 Demo；
- 最终轨迹和必要中间特征的精度对比；
- 板端性能记录；
- README、转换脚本、构建脚本和运行说明。

### 2.2 当前不包含

- 模型训练或微调；
- 训练数据制作；
- Habitat/EVT-Bench 完整评测；
- 摄像头接入；
- ROS2；
- Unitree Go2 控制；
- 机器人运动学适配；
- 真实机器人闭环跟踪验证；
- Jetson/TensorRT 部署复现。

没有摄像头和机器人不会阻塞本任务。模型适配通过离线图片序列完成验证。

## 3. 项目目录和Git约定

Windows和Ubuntu保持相同的项目层次：

```text
v1.0.5b10/
├── AI工作流/
├── MiniCPM-Robot-main/
├── rk1820_firmware/
├── rknn3-model-zoo/
├── rknn3-runtime/
├── rknn3-toolkit/
├── 固件更新说明/
├── MiniCPM-RobotTrack工作目标.md
└── MiniCPM-RobotTrack开发移交说明.md
```

Windows当前Model Zoo远程仓库：

```text
ssh://git@10.10.10.59:8001/hpc/gongga/toolkit/rknn3-model-zoo.git
```

当前本地分支为 `master`，尚未开始任务代码修改。正式开发建议建立：

```bash
git switch -c feature/minicpm-robottrack
git push -u origin feature/minicpm-robottrack
```

Windows和Ubuntu使用同一个远程开发分支。主要开发在Ubuntu完成：

```bash
# 开始工作前
git status
git pull --rebase

# 完成一个可验证的小阶段后
git add <本阶段文件>
git commit -m "<提交说明>"
git push
```

模型权重、ONNX、RKNN、外部权重、量化数据和编译产物不提交Git。

## 4. 模型关系

MiniCPM-RobotTrack不是完整的`MiniCPM-V`或`MiniCPM-V-4`。

它使用：

```text
历史图片 + 当前图片
        │
        ├── DINOv3 ViT-S/16 ─────────┐
        │                             ├── 特征拼接、池化、VisionProjector
        └── SigLIP So400m patch14 384┘
                                              │
文本Token + 时间标记 + Control Query + 视觉Token
                                              │
                                      MiniCPM4-0.5B
                                              │
                                      Control Hidden State
                                              │
                                      Trajectory Head
                                              │
                                      [1, 8, 3]轨迹
```

RobotTrack checkpoint已经包含微调后的MiniCPM4-0.5B、Tokenizer、自定义模型代码、VisionProjector、时序Embedding、Control Query和Trajectory Head。

不需要单独下载：

- `openbmb/MiniCPM-V`；
- `openbmb/MiniCPM-V-4`；
- `openbmb/MiniCPM4-0.5B`。

`examples/MiniCPM_V_4`只用于复用MiniCPM系列的RKNN3 LLM导出、Runtime和C++工程经验，不使用其权重。

## 5. Model Zoo目录和交付结构

对外模型名称：

```text
MiniCPM-RobotTrack
```

Model Zoo目录和构建目标采用仓库现有下划线风格：

```text
examples/MiniCPM_RobotTrack/
```

目标结构可以在开发中逐步补齐：

```text
examples/MiniCPM_RobotTrack/
├── README.md
├── python/
│   ├── reference/
│   ├── dino/
│   ├── siglip/
│   ├── policy/
│   └── validation/
├── cpp/
├── model/
└── test_data/
```

大模型和转换产物应由README指导下载/生成，不提交到Git。

## 6. 固定资产

### 6.1 MiniCPM-RobotTrack

来源：

```text
openbmb/MiniCPM-RobotTrack
```

完整snapshot需要包含：

- `config.json`；
- `configuration_minicpm.py`；
- `configuration_robottrack.py`；
- `modeling_minicpm.py`；
- `modeling_robottrack.py`；
- Tokenizer文件；
- `model.safetensors`或完整分片权重。

建议参考工程中的存放位置：

```text
MiniCPM-Robot-main/MiniCPM-RobotTrack/
└── minicpm_robot_track/checkpoints/MiniCPM-RobotTrack/
```

### 6.2 DINOv3

```text
repo: facebook/dinov3-vits16-pretrain-lvd1689m
revision: 114c1379950215c8b35dfcd4e90a5c251dde0d32
```

DINOv3是gated模型，需要Hugging Face账号先接受许可。

### 6.3 SigLIP

```text
repo: google/siglip-so400m-patch14-384
revision: 9fdffc58afc957d1a03a25b10dba0329ab15c2a3
```

### 6.4 官方离线样例

```text
MiniCPM-Robot-main/MiniCPM-RobotTrack/sim_data/sample/
├── frames/
└── jsonl/
```

JSONL中的waypoints是数据标签，不是官方模型的预测结果。转换精度基准必须由官方PyTorch模型实际运行产生。

## 7. 现有代码参考顺序

按以下优先级复用，不重新从零设计：

1. `MiniCPM-Robot-main/MiniCPM-RobotTrack/`
   - RobotTrack真实模型定义；
   - DINOv3和SigLIP输入输出；
   - 历史帧组织；
   - 官方样例和PyTorch推理流程。

2. `rknn3-model-zoo/examples/MiniCPM_V_4`
   - MiniCPM系列LLM导出；
   - `causal_llm_to_onnx`；
   - `load_llm`；
   - Tokenizer和Embedding导出；
   - C++ Session和多模型串联。

3. `rknn3-model-zoo/examples/Qwen3_Embedding`
   - 非文本生成任务；
   - `task_type=1`；
   - prefill结束后取得模型输出。

4. `rknn3-model-zoo/tested_models/Qwen3-Embedding-4B`
   - `inputs_embeds`输入；
   - 获取最后有效位置的`last_hidden_state`；
   - 普通ONNX/RKNN转换参考。

5. `rknn3-model-zoo/examples/Dino_v3`
   - DINOv3转换参考。

6. `rknn3-model-zoo/tested_models/siglip2`
   - SigLIP视觉模型转换参考。

7. `rknn3-model-zoo/tested_models/smolvla`
   - VLA模型拆分和Action Head参考。

优先尝试已有程序和经验；只有实际出现算子、shape、内存、接口或精度问题时再针对性处理。

## 8. 推荐实现和验证顺序

## 阶段1：建立官方PyTorch黄金基准

第一阶段先不转换RKNN。

使用官方checkpoint、DINOv3、SigLIP和`sim_data/sample`，跑通从图片与文本到完整轨迹的PyTorch推理。

保存：

```text
golden/
├── metadata.json
├── input_ids.npy
├── attention_mask.npy
├── dino_output.npy
├── siglip_output.npy
├── coarse_tokens.npy
├── fine_tokens.npy
├── control_hidden.npy
└── trajectory.npy
```

最低通过条件：

- 完全离线加载；
- 输出shape为`[1, 8, 3]`；
- 无NaN/Inf；
- 同一输入重复运行结果稳定；
- 所有中间结果的shape、dtype和含义明确。

这是后续所有转换的唯一数值基准。

## 阶段2：DINOv3 ONNX与RKNN3

1. 优先复用官方RobotTrack的DINO ONNX Wrapper；
2. 确认输入尺寸、归一化、patch/register token处理和输出节点；
3. 比较PyTorch与ONNX；
4. 先转换非量化RKNN；
5. 再尝试量化；
6. 比较Simulator/板端与PyTorch结果。

不要只验证模型能加载，必须保存并比较输出特征。

## 阶段3：SigLIP ONNX与RKNN3

1. 使用官方固定的So400m patch14 384；
2. 优先复用官方RobotTrack SigLIP ONNX Wrapper；
3. 确认视觉token、CLS处理和池化方式；
4. 比较PyTorch与ONNX；
5. 先转换非量化RKNN；
6. 再尝试量化；
7. 确认输出能与DINO特征正确拼接。

## 阶段4：RobotTrack Policy适配

RobotTrack Policy包含：

- VisionProjector；
- TemporalMarkerEncoder；
- Control Query；
- MiniCPM4-0.5B；
- Trajectory Head。

优先执行：

1. 编写PyTorch Export Wrapper；
2. 将字符串输入移到图外，模型输入使用`input_ids`/`attention_mask`或`inputs_embeds`；
3. 固定或约束历史粗粒度token、当前精细token和时间索引shape；
4. 首先取得Control Query位置的最后hidden state；
5. 接入Trajectory Head并输出`[1, 8, 3]`；
6. 比较PyTorch与ONNX。

RKNN3路径优先参考：

```text
MiniCPM_V_4的MiniCPM LLM导出
        +
Qwen3_Embedding的非生成式输出
        +
RobotTrack自己的Trajectory Head
```

初版可以拆分调试。最终目标是核心学习型计算在RKNN3/RK1828执行，CPU保留图片处理、Tokenizer、历史缓存、模型调度和结果统计。

## 阶段5：量化

量化原则：

1. 先完成PyTorch→ONNX→非量化RKNN；
2. 非量化链路正确后再量化；
3. 视觉模型参考现有DINO/SigLIP量化配置；
4. MiniCPM4参考现有MiniCPM/Qwen LLM的W4A16等配置；
5. 每次量化后重新比较中间特征和最终轨迹；
6. 最终以轨迹误差为主要判断依据。

暂不预设拍脑袋的误差阈值。先记录非量化误差，再根据实际结果确定量化验收线。

## 阶段6：完整离线Demo

Demo输入：

```text
图片目录/序列
文本指令
模型路径
```

Demo流程：

```text
读取当前帧
  → DINO RKNN
  → SigLIP RKNN
  → coarse/fine token处理
  → 31帧历史Ring Buffer
  → 时间索引和文本Token
  → RobotTrack Policy RKNN
  → 输出8×[x,y,yaw]
```

必须覆盖历史尚未填满到填满后的全过程。官方Policy对不足历史帧的补齐行为应保持一致。

## 阶段7：板端验证与交付

在RK3588 + RK1828 Linux板上使用固定图片序列运行，不接摄像头和机器人。

验证：

- 固件/Runtime和b10匹配；
- 所有RKNN模型成功加载；
- 完整流水线输出`[1,8,3]`；
- 连续运行稳定；
- 无明显内存增长；
- 保存板端轨迹；
- 记录各子模型和端到端延迟；
- 记录内存、模型和外部权重大小；
- 与PyTorch Golden比较。

## 9. 精度记录

每一级都使用完全相同的输入：

```text
PyTorch FP
    ↓
ONNX Runtime
    ↓
非量化RKNN
    ↓
量化RKNN
    ↓
RK3588 + RK1828板端
```

记录：

- shape和dtype；
- MAE；
- RMSE；
- 最大绝对误差；
- cosine similarity（视觉和hidden特征）；
- 每个waypoint的XY欧氏距离；
- 每个waypoint的yaw误差；
- 是否出现NaN/Inf；
- 重复运行稳定性。

## 10. b10板端组件

当前开发统一使用b10：

```text
rknn3-toolkit
rknn3-runtime
rknn3-model-zoo
rk1820_firmware
```

RK3588 EVB10 + EXT-SODIMM RK182x + Linux增量更新四个文件：

```text
rk1820_firmware/EXT_SODIMM_MEM/update.img
    → /lib/firmware/rknn3_rk1820.img

rknn3-runtime/rknn3-api/Linux/aarch64/librknn3_api.so
    → /usr/lib/

rknn3-runtime/rknn3-api/Linux/aarch64/librknn3_api_rkcp.so
    → /usr/lib/

rknn3-runtime/rknn3_transfer_proxy/linux-aarch64/rknn3_transfer_proxy
    → /usr/bin/
```

b10为内测版本，命令显示的对外版本字符串可能仍是1.0.4，不能只凭该字符串判断是否更新成功。

## 11. 完成交付的判断标准

以下全部满足后，任务基本结束：

- [ ] 新增`examples/MiniCPM_RobotTrack/`；
- [ ] 提供官方资产下载和摆放说明；
- [ ] 提供PyTorch Golden生成脚本；
- [ ] 提供ONNX导出脚本；
- [ ] 提供RKNN3转换和量化脚本；
- [ ] 提供板端可执行Demo；
- [ ] 输入官方固定图片序列和提示词；
- [ ] 板端逐帧输出`[1,8,3]`轨迹；
- [ ] 提供PyTorch/ONNX/RKNN对比结果；
- [ ] 提供板端耗时、内存和模型大小；
- [ ] README可以由其他开发者复现；
- [ ] 大模型和转换产物未提交Git；
- [ ] 代码提交到共同的开发分支。

## 12. Ubuntu到位后的第一批操作

```bash
cd <Ubuntu工作区>/v1.0.5b10/rknn3-model-zoo

git remote -v
git status
git branch --show-current
git pull --rebase
```

如果开发分支尚未建立：

```bash
git switch -c feature/minicpm-robottrack
git push -u origin feature/minicpm-robottrack
```

然后按顺序执行：

1. 检查b10 Toolkit、Runtime和Model Zoo目录；
2. 下载并检查三份模型资产；
3. 在官方参考工程中跑通PyTorch；
4. 编写Golden生成脚本；
5. 在Model Zoo中创建`examples/MiniCPM_RobotTrack`骨架；
6. 先从DINOv3开始做ONNX和RKNN3验证。

第一个开发里程碑：

> 使用官方sample跑通完整PyTorch推理，保存可重复的`[1,8,3]`轨迹和DINO/SigLIP/Policy关键中间结果。

## 13. 阻塞说明格式

只有实际开发被阻塞时才记录，不做额外前置确认。

```text
阻塞阶段：
使用版本：
执行命令：
输入模型/文件：
预期结果：
实际错误：
完整日志：
已经尝试：
当前判断：
需要的支持：
```

优先继续完成不受该问题影响的其他子模块。
