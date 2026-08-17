# MiniCPM-RobotTrack Auto Review 报告

## 1. 审查范围

本次审查针对 `rknn3-model-zoo` 中新增的 MiniCPM-RobotTrack RKNN3 部署示例，覆盖以下内容：

- 模型与资产下载
- 官方 PyTorch Golden 生成
- DINOv3、SigLIP、Policy ONNX 导出
- ONNX 到 RKNN3 转换及量化
- RK3588 + RK1828 协处理器部署
- RK3572 Native NPU 部署
- C++ JSONL 批量推理
- CPU 数据路径优化
- 调试张量输出与 Profile
- 最终 `[1, 8, 3]` 轨迹保存和误差验证

审查以整个 MiniCPM-RobotTrack 功能分支相对 `master` 的完整改动为范围，主要提交包括：

```text
feat: add MiniCPM-RobotTrack RKNN3 deployment example
perf: optimize MiniCPM-RobotTrack runtime data path
```

当前结论基于静态代码审查。模型转换、交叉编译和板端实测结果仍需纳入最终 MR 验收材料。

## 2. 评分标准

根据 GitLab Auto Review 示例，可以明确推断出以下评分维度：

| 评分项 | 分值 |
| --- | ---: |
| 功能实现的正确性与健壮性 | 40 |
| 安全性与潜在风险 | 30 |
| 是否符合最佳实践 | 20 |
| 性能与资源利用效率 | 5 |
| Commit 信息的清晰性与准确性 | 5 |
| **总分** | **100** |

GitLab Auto Review 的隐藏 Prompt、扣分细则和合入阈值不可见，因此本报告依据上述公开评分维度进行等价评估。

## 3. 问题描述和优化建议

### 3.1 Golden 没有覆盖正式部署路径

当前 `--golden` 使用旧 FP32 推理链，而正常 JSONL Demo 使用新 FP16 优化链。

旧 Golden 路径包括：

```text
run()
VisionFeatures<float>
build_policy_sequence<float>()
position_ids int64
```

正式板端路径包括：

```text
run_float16()
VisionFeaturesFloat16
build_policy_sequence_float16()
position_ids int32
```

因此，Golden 成功只能证明旧 FP32 链正确，不能证明正式 FP16 部署链正确。

建议：

1. 让 Golden 和正常 JSONL Demo 共享同一条 FP16 推理链。
2. Golden 模式只负责准备输入、调用统一推理链、加载官方轨迹并比较。
3. 增加至少一条“单条 JSONL + 官方轨迹”的优化路径回归测试。
4. 优化路径误差超过验收线时返回非零状态。

### 3.2 FP16 优化存在静默精度降级风险

`read_output_float16()` 在 RKNN 输出为 FP16 时会直接复制，这是合理的；但当 RKNN 输出不是 FP16 时，也会先读取并强制转换成 FP16。

如果模型资产或 Toolkit 行为发生变化，程序可能继续运行，却在无提示的情况下损失精度。

建议在模型初始化时校验实际 I/O 契约：

| 模型 | 期望输入 | 期望输出 |
| --- | --- | --- |
| DINOv3 | UINT8 或约定的视觉输入类型 | FLOAT16 coarse/fine |
| SigLIP | UINT8 或约定的视觉输入类型 | FLOAT16 coarse/fine |
| Vision Adapter | FLOAT16 | FLOAT16 |
| Policy Backbone | FLOAT16、FLOAT16、INT32 | FLOAT16 |
| Trajectory Head | FLOAT16 | FLOAT16 |

当 I/O dtype 与发布模型契约不一致时，应明确报错，而不是静默降精度。

### 3.3 DINOv3 存在非等价图修改

`prepare_board_onnx.py` 将 DINOv3 第 0 层 Attention 的 Q 输入除以默认值 48，以规避测试路径上的 FP16 溢出。

该修改没有数学补偿，会改变 Attention logits 和 softmax 权重，属于模型语义变更，而不只是数值稳定化。

建议在 MR 中提供：

- 未修改 ONNX 在 RKNN3 上失败的具体日志
- 修改前后 DINO 特征 cosine、MAE、RMSE 和 MaxAbs
- 修改前后最终 `[1, 8, 3]` 轨迹误差
- STT、DT、AT 多类样例结果
- 为什么选择 48 的实验依据
- 明确的验收条件

### 3.4 RK3572 单核约束没有完全落实

目标平台约束应统一为：

```text
RK1828：core_num=8，core mask=0xff
RK3572：core_num=1，core mask=0x1
```

当前转换脚本虽然会给 RK3572 默认设置单核，但仍允许用户显式传入 2～8 核；C++ 默认 core mask 仍为 `0xff`，README 中也存在 `0xff` 与 `0x1` 的矛盾说明。

建议：

- `platform=rk3572` 时强制校验 `core_num == 1`
- RK3572 编译目标默认使用 `0x1`
- RK1828 默认使用 `0xff`
- 普通运行、Golden 和 Profile 三处文档保持一致

### 3.5 Python 环境定义存在冲突

Model Zoo 根环境与 MiniCPM-RobotTrack example 的直接冲突如下：

| 依赖 | Model Zoo 根环境 | RobotTrack example |
| --- | --- | --- |
| NumPy | `<=1.26.4` | `>=2.0` |
| Transformers | `==4.51.3` | `>=4.56,<5` |

官方 MiniCPM-RobotTrack 环境使用：

```text
numpy==1.26.4
transformers==4.57.0
onnx==1.17.0
```

建议：

- 仓库根 `requirements.txt` 作为 RKNN3 Toolkit 转换环境
- example 的 `python/requirements.txt` 作为官方模型和 ONNX 导出环境
- example 的 NumPy 改成 `numpy==1.26.4`
- Transformers 改成实际验证版本 `transformers==4.57.0`
- Torch、ONNXRuntime 等依赖记录本次成功导出的确切版本
- README 明确两个环境的创建、激活和切换过程
- 不要在 Toolkit 环境直接安装 example 的完整导出依赖

### 3.6 C++ 存在重复推理实现

旧 FP32 Golden 链和新 FP16 部署链分别实现了：

- 视觉模型运行
- 视觉特征池化
- 历史帧打包
- Policy sequence 构造
- Adapter、Backbone 和 Head 调用

这导致 `robot_track.cc` 接近 1800 行，并且两条路径已经产生行为差异。

建议：

1. Golden 改走统一 FP16 部署链。
2. 删除旧 FP32 `run_robot_track()` 推理实现。
3. 删除只服务于旧链的 `VisionFeatures`、`run_vision()`、`pack_visual()` 和 `build_policy_sequence()`。
4. 保留 Golden 比较能力，但不保留独立推理实现。

### 3.7 未池化视觉输出兼容路径可能属于历史冗余

标准导出流程始终执行：

```text
DINO/SigLIP ONNX
→ prepare_pooled_vision_onnx.py
→ coarse/fine 双输出
```

因此，单一 576-token 完整输出及 CPU 池化逻辑不会被标准发布模型使用。

建议确认是否仍需兼容旧的未池化模型：

- 如果不需要：删除 `pooled=false`、`VisionFeatures.full` 和 CPU `pool_visual()` 兼容逻辑。
- 如果需要：在 README 中明确其兼容用途，并纳入测试矩阵。

### 3.8 模型资产供应链和可复现性不足

模型下载使用浮动的 `revision="master"`，Policy 加载使用 `trust_remote_code=True`。

虽然模型来源可信，但上游更新后，相同命令可能生成不同的 ONNX/RKNN。

建议：

- 固定或允许显式传入模型 revision
- 在 Golden 和转换报告中记录三个模型的实际 commit/revision
- 记录 Toolkit、Torch、Transformers、ONNX 和 ONNXRuntime 版本
- 对关键资产记录大小或哈希

## 4. 性能优化评估

### 4.1 已实现的有效优化

- 视觉模型使用 UINT8 输入且不开启 debug 时，跳过无用的 DINO/SigLIP FP32 归一化缓存。
- 每张唯一图片可减少约 3.375 MiB 的两份 FP32 图像缓存。
- 视觉特征、Adapter 输出、Policy sequence 和 hidden 尽量保持 FP16。
- 减少 FP16→FP32→FP16 往返转换。
- 连续 tensor 增加 `memcpy` 快速路径。
- JSONL 批次内对重复图片去重并复用视觉特征。
- 大型中间数组按阶段释放，降低内存峰值。
- 将耗时拆分为 startup、inference 和 output。
- README 已说明 batch average 会受图片去重影响。

### 4.2 后续可继续优化

- 连续且完全覆盖的输入不必先对整个 `aligned_size` 执行 `memset`
- `run_with_reader()` 每帧仍创建临时 `vector<vector<T>>`
- 可以增加预分配输出或 `run_into()` 接口
- 两个视觉模型都不需要 UINT8 输入时，可以不保存整批 RGB buffer
- debug 和大量日志会进入 inference 时间，应明确性能测试必须关闭
- `total_ms` 当前不包括模型析构和 Runtime 释放
- 对持续机器人推理，应将五个模型、Tokenizer 和 PolicyAssets 抽成常驻 Session

## 5. 调试和测试代码评估

以下能力有实际价值，不建议删除：

- `generate_golden.py`
- `--golden`
- `debug_dir` 中间 tensor dump
- `profile-mode`
- Simulator 验证
- `skip-validation`
- `skip-simulator`
- 分阶段耗时统计

需要调整的是 Golden 的实现方式，而不是删除 Golden。

Python 脚本中存在少量公共函数重复：

- 多份 `metrics()` / `calculate_metrics()`
- 多份 `check_ret()`
- 两份 `run_script()`

可在功能稳定后抽取到 `python/common.py`，但不属于当前合入阻塞项。

## 6. 评分明细

### 6.1 功能实现的正确性与健壮性：27/40

优点：

- 已形成完整的下载、Golden、ONNX、RKNN 和 C++ 部署链路
- 输入输出 shape、文件存在性、finite 和 RKNN 返回值检查较完整
- 图像路径具有越界防护
- RKNN 资源使用 RAII 自动释放

扣分原因：

- Golden 没有验证正式 FP16 路径
- FP16 静默转换缺少模型 I/O 契约
- DINO 非等价修改缺少端到端验收依据
- RK3572 核数与默认 mask 尚未完全统一

### 6.2 安全性与潜在风险：27/30

优点：

- Python 子进程使用参数列表，没有使用 `shell=True`
- C++ 使用 canonical path 防止 JSONL 图片路径逃逸数据目录
- 未发现硬编码账号、密码、Token 或用户绝对路径
- 输出和调试路径均由用户显式指定

扣分原因：

- 浮动 `master` 配合 `trust_remote_code=True` 存在供应链和可复现性风险
- 模型资产缺少固定 revision 或完整性校验

### 6.3 是否符合最佳实践：14/20

优点：

- Python 使用 `pathlib`、类型标注和清晰的总入口
- 模型按平台和 Profile 模式隔离
- README 比仓库多数旧 example 更完整
- 错误处理和资源生命周期总体优于同仓库旧示例

扣分原因：

- requirements 环境说明不正确
- FP32/FP16 两套 C++ 链路重复
- 单文件接近 1800 行，维护成本较高
- 预处理 C++ 文件缺少统一版权头
- RK3572 Runtime 链接方式与仓库其他 example 不一致

### 6.4 性能与资源利用效率：4/5

优点：

- 跳过无用 FP32 图像归一化缓存
- 中间特征保持 FP16，降低内存与转换开销
- 图片去重和视觉特征复用有效
- 大型中间数组按阶段释放
- 已拆分 startup、inference 和 output 计时

扣分原因：

- 尚无板端优化前后对比数据
- 仍存在全 buffer `memset`、临时 vector 分配和重复复制
- 批量去重后的 average 不代表独立实时请求延迟

### 6.5 Commit 信息的清晰性与准确性：5/5

Commit 信息符合 Conventional Commits：

```text
feat: add MiniCPM-RobotTrack RKNN3 deployment example
perf: optimize MiniCPM-RobotTrack runtime data path
```

功能新增和性能优化拆分清楚，便于审查和维护。

## 7. 总分与审查判定

**总分：77/100**

**审查判定：建议修改后再合入。**

当前主要问题不是整体代码质量差，而是缺少“正式 FP16 路径与官方输出等价”的核心证据。

完成以下事项后，预计评分可以提升到 90 分以上：

1. Golden 改走正式 FP16 部署链
2. 增加 RKNN I/O dtype 契约检查
3. 提供 DINO `/48` 和最终轨迹的板端误差报告
4. 修正 RK3572 单核配置与默认 mask
5. 拆分 Python 环境并完善 README
6. 删除旧 FP32 重复推理链
7. 记录模型 revision 和完整验证环境

## 8. 板端验收清单

- [ ] 使用相同模型和输入对比优化前后 C++ Demo
- [ ] 单条 JSONL、关闭 debug/profile，测试独立请求耗时
- [ ] `all` 模式测试批量去重吞吐
- [ ] 检查所有 RKNN 输入输出 tensor dtype
- [ ] 对比 DINO、SigLIP、Adapter、Backbone、Head 中间结果
- [ ] 对比最终 `[1, 8, 3]` 轨迹
- [ ] 覆盖 STT、DT、AT 多类样例
- [ ] 第一轮作为冷启动，后续多轮统计稳定耗时
- [ ] 使用 `time -v` 或等效工具记录最大常驻内存
- [ ] 记录 RKNN3 Toolkit、Runtime、固件和模型 revision
- [ ] RK3588 + RK1828 完成转换、编译和板端测试
- [ ] RK3572 如声明支持，完成单核转换与 `0x1` mask 验证
