# MiniCPM-RobotTrack RKNN3 适配工作目标

> 本文档用于持续记录 MiniCPM-RobotTrack 在 RK3588 + RK1828 平台上的适配总目标、范围、阶段任务、验收方法和待确认事项。

## 1. 总目标

在 RK3588 Linux 主机上，通过 RK1828 运行 MiniCPM-RobotTrack 的完整离线推理。

输入：

- 连续图片序列；
- 一条自然语言目标跟踪指令。

输出：

- 每个当前帧对应的 8 个未来轨迹点；
- 输出形状为 `[1, 8, 3]`；
- 每个轨迹点表示 `[x, y, yaw]`。

最终需要证明：

1. 官方 PyTorch 模型可以作为正确性基准运行；
2. DINOv3、SigLIP 和 RobotTrack Policy 可以完成 ONNX/RKNN3 适配；
3. RKNN3 输出与相同输入下的官方 PyTorch 输出基本一致；
4. 三部分模型可以在 RK3588 + RK1828 上组成完整离线推理流水线；
5. 可以记录各子模型及整条流水线的耗时、内存和输出误差。

## 2. 已确定的项目范围

| 项目 | 当前决定 |
|---|---|
| 主控平台 | RK3588 |
| AI 协处理器 | RK1828 |
| 操作系统 | Linux |
| RKNN3 Toolkit | 1.0.5b9 |
| 测试输入 | 离线连续图片序列 + 文本指令 |
| 测试输出 | 8 个 `[x, y, yaw]` 轨迹点 |
| 摄像头接入 | 当前不包含 |
| ROS2 接入 | 当前不包含 |
| 真实机器人控制 | 当前不包含 |
| Habitat 完整仿真评测 | 当前不作为第一阶段目标 |

## 3. RobotTrack 的定位

MiniCPM-RobotTrack 不是输出目标框的传统视觉跟踪模型。

它是一个用于具身目标跟踪的视觉-语言-动作策略模型，根据：

- 自然语言指定的目标；
- 当前图像；
- 最近最多 31 帧历史图像特征；

直接预测机器人接下来应该行走的局部轨迹。

整体关系：

```text
历史图片 + 当前图片 + 文本指令
                │
                ├── DINOv3 ──┐
                │             ├── 视觉特征融合与池化
                └── SigLIP ──┘
                                  │
                         历史粗粒度视觉特征
                         当前精细视觉特征
                                  │
             文本 Token + 时间标记 + Control Query
                                  │
                         MiniCPM4-0.5B
                                  │
                         Trajectory Head
                                  │
                     8 × [x, y, yaw] 轨迹点
```

### 3.1 神经网络模型

1. **DINOv3 ViT-S/16**
   - 提取图像的空间结构和局部视觉特征。
   - 权重独立于 MiniCPM-RobotTrack checkpoint。

2. **SigLIP So400m patch14 384**
   - 提取与自然语言语义相关的视觉特征。
   - 权重独立于 MiniCPM-RobotTrack checkpoint。

3. **MiniCPM-RobotTrack Policy**
   - 主要由 MiniCPM4-0.5B、Vision Projector、时序 Embedding、Control Query 和 Trajectory Head 组成。
   - 接收文本及已经融合、池化的视觉特征。
   - 输出 `[B, 8, 3]` 轨迹。

首版预计产生三个主要 RKNN 模型：

```text
dino_v3.rknn
siglip.rknn
robottrack_policy.rknn
```

如果受 RKNN3 算子或 LLM 接口限制，RobotTrack Policy 后续可能继续拆分。

### 3.2 Host 逻辑代码

以下内容通常不属于独立神经网络模型：

- 图片读取、缩放和归一化；
- Tokenizer；
- DINOv3 和 SigLIP 特征拼接；
- coarse/fine token 池化；
- 最近 31 帧历史特征 Ring Buffer；
- 时间索引生成；
- RKNN 模型调度；
- 轨迹反归一化；
- 误差统计和耗时统计。

## 4. 测试方法和运动学边界

测试需要分为两个层级。

### 4.1 模型适配正确性测试——本项目必须完成

对完全相同的输入，比较：

```text
官方 PyTorch 输出
        ↕
ONNX Runtime 输出
        ↕
RKNN Simulator 输出
        ↕
RK3588 + RK1828 板端输出
```

主要比较：

- DINOv3 中间特征；
- SigLIP 中间特征；
- coarse/fine tokens；
- RobotTrack 最终轨迹；
- 轨迹 `x/y/yaw` 的 MAE、RMSE 和最大绝对误差。

该测试只验证模型转换前后是否等价，不需要具体机器人运动学模型。

### 4.2 机器人行为效果测试——当前不包含

该测试需要将预测的 waypoint 交给控制器，观察机器人实际运动后是否：

- 成功跟随目标；
- 避开障碍物；
- 保持合适距离；
- 避免碰撞；
- 达到预期跟踪成功率。

这一层才会受到机器人底盘运动学、速度控制器、执行延迟和真实环境影响，需要 Go2、摄像头或 Habitat 仿真环境。

当前没有对应硬件，因此不将其作为 RKNN3 模型适配的阻塞条件。

### 4.3 官方样例轨迹如何产生

官方数据处理逻辑会记录机体速度：

```text
[forward_velocity, lateral_velocity, yaw_rate]
```

然后以固定时间间隔 `dt=0.1`，在机器人当前局部坐标系中积分，生成未来 8 个 `[x, y, yaw]` 轨迹点。

因此官方样例中的 `trajectory` 可以作为数据标签使用，但 RKNN3 适配最关键的比较对象是：

> 相同输入下官方 PyTorch 模型的预测轨迹与 RKNN3 模型的预测轨迹。

不要只比较 RKNN 预测与数据标签。模型本身也可能与标签存在误差；适配正确性的重点是确认转换没有引入不可接受的新误差。

## 5. 官方参考来源

### 5.1 Hugging Face 模型仓库

<https://huggingface.co/openbmb/MiniCPM-RobotTrack>

主要用于获取和研究：

- `model.safetensors`；
- `config.json`；
- `modeling_robottrack.py`；
- `modeling_minicpm.py`；
- Tokenizer 文件；
- RobotTrack Policy 的输入输出接口；
- 官方 Policy 推理示例。

Hugging Face 页面上的推理示例接收的是已经融合好的 coarse/fine 视觉特征，不能单独代表从图片开始的完整推理。

### 5.2 GitHub 完整工程

<https://github.com/OpenBMB/MiniCPM-Robot>

重点目录：

```text
MiniCPM-Robot/MiniCPM-RobotTrack/
```

主要用于研究：

- DINOv3 和 SigLIP 视觉特征生成；
- 图片序列和历史特征处理；
- `sim_data/sample` 官方样例；
- 数据 JSONL 格式；
- PyTorch 评测入口；
- ONNX 导出参考；
- Jetson/Go2 运行时串联逻辑。

官方 `sim_data/sample` 包含：

```text
sim_data/sample/
├── frames/
└── jsonl/
```

JSONL 样例包含：

```text
images       历史图片
current      当前图片
instruction  文本指令
trajectory   未来局部轨迹
actions      原始未来动作/速度
```

### 5.3 本地 RKNN3 Model Zoo

本地仓库：

```text
D:\project\v1.0.5b9\rknn3-model-zoo
```

主要参考：

- `examples/MiniCPM_V_4`：MiniCPM 导出、RKNN3 LLM、C++ Demo 和工程结构；
- `examples/Dino_v3`：DINOv3 ONNX/RKNN 转换；
- `tested_models/siglip2`：SigLIP 转换实验；
- `tested_models/smolvla`：VLA 分块转换参考；
- `unittest`：模型转换、编译、部署、板端运行和 Benchmark 框架。

## 6. 当前仓库基础与缺口

### 6.1 已有基础

- MiniCPM-V / MiniCPM-V-4 完整示例；
- MiniCPM LLM 的 RKNN3 转换及运行时参考；
- DINOv3 转换脚本；
- SigLIP2 实验性转换脚本；
- VLA 分块转换实验；
- C++ Demo 构建框架；
- RK3588 + RK1828 部署支持；
- unittest 自动化测试框架。

### 6.2 尚未完成

- RobotTrack 专用目录；
- 官方 PyTorch baseline；
- 官方样例及 Golden 数据整理；
- RobotTrack Policy ONNX Export Wrapper；
- DINOv3 RobotTrack 输出节点适配；
- SigLIP So400m patch14 384 适配；
- RobotTrack Policy RKNN3 转换；
- 31 帧历史特征缓存；
- 三个 RKNN 模型的端到端串联；
- 离线图片序列 Demo；
- 板端精度和性能验证；
- README、测试配置和交付说明。

## 7. 分阶段工作目标

## 阶段 0：冻结版本和资产

- [ ] 确认使用 RKNN3 Toolkit 1.0.5b9；
- [ ] 确认板端 Runtime 与 RK1828 Firmware 和 1.0.5b9 匹配；
- [ ] 确认 model-zoo 的兼容基线提交；
- [ ] 固定 MiniCPM-RobotTrack checkpoint revision；
- [ ] 固定 DINOv3 checkpoint revision；
- [ ] 固定 SigLIP checkpoint revision；
- [ ] 记录模型来源、哈希、依赖版本和许可证。

完成标准：

- 所有开发者可以下载到完全相同的模型和工具；
- 不混用 1.0.5b9 Toolkit 与不兼容 Runtime/Firmware。

## 阶段 1：建立官方 PyTorch Baseline

- [ ] 准备独立的官方 PyTorch 运行环境；
- [ ] 下载 Hugging Face RobotTrack 完整 checkpoint；
- [ ] 下载 DINOv3 ViT-S/16；
- [ ] 下载 SigLIP So400m patch14 384；
- [ ] 获取官方 `sim_data/sample`；
- [ ] 跑通官方图片序列 + 指令推理；
- [ ] 保存最终 `[1, 8, 3]` 轨迹；
- [ ] 保存各子模块中间结果；
- [ ] 固定一组最小回归测试数据。

建议保存的 Golden：

```text
golden/
├── input/
│   ├── frames/
│   └── sample.json
├── dino_output.npy
├── siglip_output.npy
├── coarse_tokens.npy
├── fine_tokens.npy
├── policy_trajectory.npy
└── metadata.json
```

完成标准：

- 同一环境重复运行结果稳定；
- 能明确每个输入、输出的 shape、dtype、含义和数值范围。

## 阶段 2：DINOv3 适配

- [ ] 确认 RobotTrack 使用的具体 DINOv3 模型；
- [ ] 确认输入尺寸和归一化参数；
- [ ] 确认 CLS/register/patch token 的处理；
- [ ] 导出 DINOv3 ONNX；
- [ ] 比较 PyTorch 和 ONNX 输出；
- [ ] 转换 DINOv3 RKNN；
- [ ] 比较 ONNX、Simulator 和板端输出；
- [ ] 记录耗时、内存和模型大小。

完成标准：

- 输出 shape 满足 RobotTrack 特征融合要求；
- 输出误差满足后续 Policy 推理要求。

## 阶段 3：SigLIP 适配

- [ ] 使用 SigLIP So400m patch14 384；
- [ ] 确认输入尺寸和预处理；
- [ ] 确认所需输出节点和视觉 tokens；
- [ ] 导出 SigLIP ONNX；
- [ ] 比较 PyTorch 和 ONNX 输出；
- [ ] 转换 SigLIP RKNN；
- [ ] 比较 ONNX、Simulator 和板端输出；
- [ ] 记录耗时、内存和模型大小。

完成标准：

- 输出可以与 DINOv3 特征正确拼接；
- 输出误差满足后续 Policy 推理要求。

## 阶段 4：RobotTrack Policy 导出

- [ ] 阅读 `modeling_robottrack.py` 和 `modeling_minicpm.py`；
- [ ] 明确 Vision Projector、Temporal Embedding、Control Query 和 Trajectory Head；
- [ ] 编写 ONNX Export Wrapper；
- [ ] 将字符串指令改为 `input_ids` 和 `attention_mask`；
- [ ] 将 Tokenizer 移到模型图外；
- [ ] 去除 `.tolist()` 等 ONNX 不友好操作；
- [ ] 去除或改写动态 Python 循环；
- [ ] 固定/约束 coarse 和 fine token shape；
- [ ] 导出 RobotTrack Policy ONNX；
- [ ] 比较 PyTorch 和 ONNX 最终轨迹。

建议 Policy 输入：

```text
input_ids
attention_mask
coarse_tokens
coarse_time_indices
fine_tokens
fine_time_indices
```

建议 Policy 输出：

```text
trajectories: [B, 8, 3]
```

完成标准：

- ONNX Runtime 可以独立执行；
- ONNX 与 PyTorch 的轨迹输出基本一致；
- 输入中不包含 Python 字符串和不可导出的动态对象。

## 阶段 5：RobotTrack Policy RKNN3 转换

- [ ] 确认使用 `load_onnx` 还是需要特殊 LLM 接口；
- [ ] 排查不支持算子；
- [ ] 完成第一版高精度转换；
- [ ] 运行 RKNN Simulator；
- [ ] 与 ONNX/PyTorch 比较；
- [ ] 部署到 RK1828；
- [ ] 记录耗时、模型大小、外部权重大小和内存；
- [ ] 根据结果选择量化方案。

量化原则：

1. 先跑通高精度版本；
2. 再优化模型大小和速度；
3. 每次量化都重新比较最终轨迹；
4. 不只比较单层误差，还要关注轨迹误差是否累积。

## 阶段 6：完整离线推理流水线

- [ ] 实现图片目录读取；
- [ ] 实现文本 Tokenizer；
- [ ] 实现 DINOv3/SigLIP 推理调度；
- [ ] 实现特征拼接与 coarse/fine 池化；
- [ ] 实现最多 31 帧历史 Ring Buffer；
- [ ] 实现时间索引生成；
- [ ] 调用 RobotTrack Policy；
- [ ] 输出并保存每帧的 8 个轨迹点；
- [ ] 记录各阶段耗时；
- [ ] 支持第一帧到历史缓存填满的完整过程。

完成标准：

```text
离线图片序列 + 文本指令
        ↓
RK3588 + RK1828
        ↓
逐帧输出 [1, 8, 3] 轨迹
```

连续运行过程中：

- 不崩溃；
- 不泄漏内存；
- 历史帧顺序正确；
- 当前帧和历史帧不会错位；
- 输出 shape 和 dtype 稳定。

## 阶段 7：验证、文档和仓库集成

- [ ] 增加 PyTorch/ONNX/RKNN 结果比较脚本；
- [ ] 输出 MAE、RMSE、最大绝对误差；
- [ ] 输出各子模型及端到端延迟；
- [ ] 输出内存和模型大小；
- [ ] 添加 README；
- [ ] 添加模型下载与转换说明；
- [ ] 添加板端部署和运行说明；
- [ ] 根据成熟度放入 `tested_models/` 或 `examples/`；
- [ ] 根据要求添加 unittest 配置；
- [ ] 完成代码评审和提交说明。

## 8. 初步验收标准

在负责人给出正式误差和性能阈值之前，先使用以下验收原则。

### 功能验收

- [ ] 三个主要模型均能完成转换；
- [ ] 三个主要模型均能在目标板运行；
- [ ] 支持离线连续图片；
- [ ] 支持文本指令；
- [ ] 支持最多 31 帧历史；
- [ ] 每帧输出 `[1, 8, 3]`；
- [ ] 可以保存结果与运行日志。

### 精度验收

- [ ] 每个阶段均有 PyTorch Golden；
- [ ] ONNX、Simulator、板端误差均可量化；
- [ ] 不出现 NaN/Inf；
- [ ] 不出现明显方向翻转、尺度错误或时间顺序错误；
- [ ] 最终轨迹相对 PyTorch 不出现不可解释的明显偏差。

### 性能验收

正式阈值待定，第一阶段至少记录：

- DINOv3 延迟；
- SigLIP 延迟；
- RobotTrack Policy 延迟；
- 特征融合和历史管理延迟；
- 端到端单帧延迟；
- 峰值内存；
- 各 RKNN 模型大小。

## 9. 当前待确认事项

- [ ] 1.0.5b9 对应的 model-zoo 精确基线提交；
- [ ] 1.0.5b9 对应的板端 Runtime 和 Firmware；
- [ ] RobotTrack Policy 是否能作为单个普通 ONNX/RKNN 转换；
- [ ] 最终量化方式；
- [ ] 正式轨迹误差阈值；
- [ ] 正式性能指标；
- [ ] 最终代码进入 `tested_models/` 还是 `examples/`；
- [ ] 是否要求 C++ Demo；
- [ ] 是否要求接入 GitLab CI/unittest。

## 10. 当前推荐实施顺序

```text
固定版本和模型资产
        ↓
跑通官方 PyTorch + 官方 sample
        ↓
保存完整 Golden
        ↓
先转 DINOv3
        ↓
再转 SigLIP
        ↓
改写并导出 RobotTrack Policy
        ↓
转换 RobotTrack Policy RKNN
        ↓
Python 串联完整离线推理
        ↓
RK3588 + RK1828 板端运行
        ↓
精度和性能统计
        ↓
README / unittest / C++ Demo
```

## 11. 一句话总目标

> 不依赖摄像头和真实机器人，使用官方连续图片样例和文本指令，在 RK3588 + RK1828 Linux 平台上复现 MiniCPM-RobotTrack 的完整轨迹预测，并证明 RKNN3 输出相对官方 PyTorch 基准没有不可接受的转换误差。
