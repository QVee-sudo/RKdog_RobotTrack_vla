# MiniCPM-RobotTrack 代码审查报告

> 审查日期：2026-07-29  
> 审查分支：`feature/minicpm-robottrack`  
> 审查范围：`examples/MiniCPM_RobotTrack`  
> 参考文档：`D:\project\v1.0.5b10\合并申请说明.md`

## 一、审查结论

本版本相比前一版本有明显提升：

- 正式推理链已经收敛；
- Golden 和普通运行共用正式 FP16 推理流程；
- 删除了旧的重复 CPU/FP32 推理路径；
- 已增加五个 RKNN 模型的输入输出 dtype 校验；
- RK3572 单核限制已经同时落实到转换脚本和 C++ 运行端；
- 模型下载增加了 SHA256 校验和 manifest；
- RK1828、RK3572 的量化配置与合并申请说明基本一致。

不过，当前仍存在 3 个建议在合并前修复的问题：

1. Golden 回归即使精度严重不达标也会返回成功；
2. ONNX/Golden 导出环境没有锁定，不能稳定复现本次结果；
3. 模型下载默认使用可变的 `master`，且下载范围大于哈希校验范围。

当前审查建议为：

> **Request changes：修复主要问题后再合并。**

## 二、主要问题

### P1：Golden 回归即使结果错误也会返回成功

涉及文件：

- `examples/MiniCPM_RobotTrack/cpp/robot_track.cc`
- `examples/MiniCPM_RobotTrack/cpp/main.cc`

`robot_track.cc` 中的 `print_metrics()` 只打印以下指标：

- Cosine
- MAE
- RMSE
- MaxAbs

该函数不返回是否通过，也没有判断精度阈值。

随后 `main.cc` 中的 Golden 分支只要满足以下条件，就会返回 `EXIT_SUCCESS`：

- Golden shape 为 `[1,8,3]`；
- 推理过程没有发生 Runtime 异常；
- 最终生成了一条轨迹。

即使 Cosine 很低或者 MaxAbs 很大，程序仍然会返回成功。这会导致自动回归测试出现假阳性。

建议：

1. 定义 Golden 指标结构，例如：

   ```cpp
   struct GoldenMetrics {
       double cosine;
       double mae;
       double rmse;
       double max_abs;
   };
   ```

2. 让 Golden 比较函数返回指标和 pass/fail；
3. 设置最低 Cosine 和最高 MaxAbs；
4. 精度超过阈值时返回非零；
5. 可以为 RK1828 和 RK3572分别设置阈值；
6. 如果暂时不准备设置阈值，应将功能名称改为 `Golden comparison`，不要称为 `Golden regression`。

这是当前最需要优先修复的问题。

### P2：导出环境没有锁定，无法稳定复现本次模型

涉及文件：

`examples/MiniCPM_RobotTrack/python/requirements.txt`

当前依赖使用了较宽的范围：

```text
modelscope>=1.31,<2
numpy>=1.23,<1.24
Pillow>=10,<12
torch>=2.4,<2.8
transformers>=4.56,<4.58
safetensors>=0.4,<1
sentencepiece>=0.2,<1
onnx>=1.17,<1.19
onnxruntime>=1.22,<1.24
```

官方 MiniCPM-RobotTrack 参考工程中的主要版本为：

```text
transformers==4.57.0
numpy==1.26.4
Pillow==11.1.0
safetensors==0.7.0
onnx==1.17.0
```

当前配置存在两个问题：

1. `numpy>=1.23,<1.24` 与官方的 `numpy==1.26.4` 不一致，而且 README 没有解释采用旧版本的原因；
2. Torch、Transformers、ONNX 和 ONNXRuntime 都没有锁定到本次实际验证版本。

不同时间重新安装环境时，可能得到不同版本的依赖，从而改变：

- PyTorch 官方输出；
- ONNX 导出图；
- 算子融合结果；
- Golden 数据；
- 最终 RKNN 转换结果。

建议：

1. 将本次实际验证成功的 Python 版本写入 README；
2. 精确锁定本次实际使用的导出依赖；
3. 导出环境与 RKNN3 Toolkit 环境继续保持隔离；
4. 可以拆分为：

   ```text
   requirements-export.txt
   requirements-toolkit.txt
   ```

   或明确说明 Toolkit 环境使用仓库根目录的依赖，不重复安装 Export 依赖。

### P2：模型下载 revision 可变，校验范围不完整

涉及文件：

`examples/MiniCPM_RobotTrack/python/download_model.py`

当前三个模型仓库默认使用：

```python
revisions = {name: "master" for name in ASSETS}
```

`master` 是可变引用。远端模型仓库更新后，用户重新执行 README 中的默认下载命令，可能出现：

1. 下载到与本次验证不同的模型；
2. 下载完成后 SHA256 校验失败；
3. 用户不知道应该指定哪个历史 revision 才能获取本次验证资产。

此外，Policy 模型使用了以下通配符：

```python
"*.json",
"*.model",
"*.py",
"*.safetensors",
```

但 SHA256 只校验 `required_files` 中列出的部分文件。因此，下载范围大于实际校验范围。

建议：

1. 将三个模型的默认 revision 固定为本次验证过的 ModelScope commit/revision；
2. manifest 同时记录请求 revision 和解析后的实际 revision；
3. 尽量使用明确的文件列表代替 `*.py`、`*.json`；
4. 对所有下载并可能参与模型加载或执行的 Python/config 文件校验哈希；
5. `--skip-hash-check` 可以继续保留，但应明确说明仅用于用户主动验证其他模型版本。

现有 SHA256 机制方向正确，但还没有完全实现模型资产的稳定复现。

## 三、次要问题

### P2：README 没有说明 Golden 验证流程

`python/export_onnx.py` 会自动调用：

```text
generate_golden.py
```

C++ Demo 也实现了：

```text
--golden
```

但是 README 没有说明：

- Golden 文件生成在哪里；
- 如何单独运行 `generate_golden.py`；
- 如何选择 JSONL sample；
- 板端 `--golden` 的完整命令；
- Cosine、MAE、RMSE、MaxAbs 分别如何理解；
- 什么指标表示验证通过；
- 合并申请中的精度数据使用了哪条命令采集。

建议在 README 中新增“Golden 精度验证”章节，例如：

```bash
python generate_golden.py \
    --reference-root /path/to/MiniCPM-Robot/MiniCPM-RobotTrack \
    --sample-index 0 \
    --output-dir ../golden
```

板端示例：

```bash
./rknn_minicpm_robot_track_demo \
    --golden \
    ./model \
    ./data \
    ./data/jsonl/stt.jsonl \
    ./output \
    ./golden/trajectory.npy \
    0 \
    0xff 0xff 0xff
```

RK3572 的三个 core mask 应改为 `0x1`。

### P3：`.gitignore` 与合并申请描述不一致

合并申请说明中写道：

> 模型权重、ONNX、RKNN3、转换缓存、板端输出和测试日志均由 `.gitignore` 排除。

但当前 `.gitignore` 只有：

```gitignore
/golden/
/model/
!/data/
!/data/**
/.cache/
tmp/
__pycache__/
*.pyc
```

默认运行命令会生成：

```text
output/
debug/
```

测试时还可能生成：

```text
*.log
```

这些内容目前没有被忽略。

建议补充：

```gitignore
/output/
/debug/
*.log
```

目前分支没有误提交这些文件，因此这是仓库维护问题，不是当前功能错误。

### P3：`--platform` 大小写处理不完整

`export_rknn.py` 使用：

```python
args.platform.lower() == "rk3572"
```

判断 RK3572，但生成输出目录时仍使用原始字符串：

```python
default_dir = f"{args.platform}_profile" if args.profile_mode else args.platform
```

如果执行：

```bash
python export_rknn.py --platform RK3572
```

会生成：

```text
model/RK3572
```

但 CMake 会将平台转为小写，并查找：

```text
model/rk3572
```

建议在参数解析后统一：

```python
args.platform = args.platform.lower()
```

并把平台限制为：

```python
choices=("rk1828", "rk3572")
```

### P3：RK3572 直接链接 Native Runtime 与仓库通用方式不一致

当前 `cpp/CMakeLists.txt` 在 RK3572 下直接链接：

```text
librknn3_api_native.so
```

而 Model Zoo 的通用设计是：

1. Demo 链接 `librknn3_api.so`；
2. 安装包同时携带对应后端：
   - RK3588/RK3576：`librknn3_api_rkcp.so`
   - RK3572：`librknn3_api_native.so`

当前实现已经通过板端测试，因此不能直接判定为功能错误，但它偏离了仓库其他 Example 的 Runtime 接入方式。

建议：

- 如果直接链接 Native Runtime 是 RK3572 的必要条件，应在 CMake 中增加注释说明；
- 如果不是必要条件，建议恢复链接 `${LIBRKNNAPI}`，由基础 API 加载 Native 后端。

该项可以作为非阻塞维护建议。

## 四、合并申请说明核验结果

| 合并申请声明 | 核验结果 | 说明 |
|---|---|---|
| 提供模型下载、ONNX、RKNN3 和 C++ 部署完整流程 | 通过 | 对应脚本和 README 均存在 |
| 支持 RK3588 + RK1828 | 通过 | 使用 RKCP Runtime、RK1828 模型和 8 Core 配置 |
| 支持 RK3572 Native | 通过 | CMake、模型目录和单核限制已经区分 |
| RK3572 固定 1 Core、mask `0x1` | 通过 | 转换端和 C++ 端均有检查 |
| RK1828 默认 8 Core、mask `0xff` | 通过 | 与导出脚本和 C++ 默认值一致 |
| 五模型 I/O dtype 初始化校验 | 通过 | DINO、SigLIP、Adapter、Backbone、Head 均已校验 |
| Golden 与普通运行共用正式 FP16 推理链 | 通过 | 两种模式均调用 `run_robot_track_sequence()` |
| Golden 回归可用于结果判定 | 部分通过 | 会计算指标，但没有阈值和失败判定 |
| 模型资产 SHA256 校验 | 部分通过 | 仅校验 required files，revision 未固定 |
| 板端输出和测试日志被忽略 | 不通过 | `.gitignore` 未覆盖 output/debug/log |
| Profile 默认关闭 | 通过 | 需要转换和运行两侧显式开启 |
| Profile 模型不覆盖发布模型 | 通过 | 使用独立 `<platform>_profile` 目录 |
| 没有提交模型和临时产物 | 通过 | 当前 Git 跟踪文件中未发现相关产物 |

## 五、代码质量与规范性评价

### 5.1 C++ 推理代码

优点：

- 删除了旧的重复推理入口；
- Golden 和正式运行复用同一路径；
- RKNN 资源使用 RAII 方式释放；
- 模型输入元素数量和 dtype 均有检查；
- 支持 stride tensor；
- 输入和输出 Buffer 均有边界检查；
- JSONL 图片路径限制在 `data_root` 内，防止路径越界；
- 支持多条 JSONL 输入和图片去重；
- 调试张量输出默认关闭；
- 中间大 Buffer 使用后主动释放；
- 错误通过异常统一转为 RKNN 错误码。

可维护性建议：

- `robot_track.cc` 当前约 1370 行；
- 可以在后续维护中拆分为：
  - RKNN 模型封装；
  - Policy sequence 组装；
  - Golden 指标；
  - Profile；
  - 推理调度。

该文件目前仍具有清晰的内部结构，不属于合并阻塞项。

### 5.2 Python 转换代码

优点：

- ONNX 导出、RKNN 转换和 Golden 生成职责清晰；
- 总入口使用子进程串联，某一步失败后能够停止；
- RK3572 单核限制已下沉到各转换脚本；
- Profile 模型独立输出；
- 转换报告包含 Toolkit 版本、模型大小、量化方式和输入输出契约；
- 没有发现临时测试脚本或无意义的重复脚本。

改进点：

- 依赖版本需要锁定；
- 平台参数需要标准化；
- ModelScope revision 应固定；
- 资产校验范围应覆盖全部执行资产。

### 5.3 README

优点：

- 模型准备、ONNX 导出、RKNN 转换、编译和运行主流程完整；
- RK1828 与 RK3572 的平台关系说明清楚；
- Profile 默认关闭和开启方法说明完整；
- Core mask 参数和平台限制说明清楚。

改进点：

- 缺少 Python 版本和精确依赖版本；
- 缺少 Golden 生成与板端对比流程；
- 缺少精度通过阈值；
- 建议注明样例数据来自官方 `sim_data/sample`；
- 可以补充 DINOv3、SigLIP 和 MiniCPM-RobotTrack 的许可证提示。

## 六、冗余及调试代码检查

本次没有发现应该删除的临时程序或无意义程序。

以下内容均有保留价值：

| 内容 | 结论 | 原因 |
|---|---|---|
| `generate_golden.py` | 保留 | 用于生成 PyTorch 参考输出 |
| debug tensor 输出 | 保留 | 用于定位 ONNX、RKNN 和板端中间特征偏差 |
| Profile 动态 API | 保留 | 用于逐算子性能分析，默认关闭 |
| 转换报告 JSON | 保留 | 用于记录模型配置和 Toolkit 版本 |
| 三组样例 JSONL | 保留 | 覆盖 STT、DT 和 AT 输入场景 |
| 图片去重逻辑 | 保留 | 多条序列推理时减少重复视觉模型计算 |

旧的重复 CPU/FP32 推理路径已经删除，这次优化是有效的。

## 七、静态检查结果

本次完成的只读检查包括：

- 分支工作区状态检查；
- `origin/master...HEAD` 差异范围检查；
- `git diff --check`；
- Python AST 语法解析；
- JSONL 语法和字段完整性检查；
- JSONL 图片引用检查；
- 样例数据与官方工程 SHA256 对比；
- 模型转换参数一致性检查；
- RK3572 单核限制检查；
- C++ Golden 和普通推理入口检查；
- dtype 契约检查；
- 模型、日志、缓存和调试产物检查；
- 本地绝对路径和内部 IP 泄漏检查。

检查结果：

```text
分支工作区：干净
变更范围：仅新增 examples/MiniCPM_RobotTrack
变更文件：32
新增行数：5215
Python 文件：12 个，AST 解析全部通过
JSONL 记录：6 条，全部有效
图片引用：全部存在
样例数据：与官方 sim_data/sample 逐文件 SHA256 一致
git diff --check：通过
模型/ONNX/RKNN/Golden 产物：未提交
本地路径和内部 IP：未发现泄漏
```

由于当前审查环境没有完整模型、RKNN3 Toolkit、交叉编译器和目标板，未重新执行：

- ONNX 导出；
- RKNN3 模型转换；
- Linux/aarch64 编译；
- RK3588 + RK1828 板端测试；
- RK3572 板端测试；
- 合并申请中的性能和精度数据复测。

因此，合并申请中的性能与精度数字目前属于板端测试结果声明，建议将原始命令、Runtime 版本和日志作为 MR 评论或附件保留。

## 八、GitLab Auto Review 评分

### 8.1 功能实现的正确性与健壮性：34/40

优点：

- 双平台部署流程完整；
- 五模型推理链正确分层；
- dtype、shape、路径和 Core mask 检查比较充分；
- 正式 FP16 推理路径已经统一。

扣分原因：

- Golden 回归没有精度阈值；
- 错误轨迹仍可能返回成功；
- 平台参数大小写处理不完整。

### 8.2 安全性与潜在风险：27/30

优点：

- JSONL 图片路径有 `data_root` 越界保护；
- 模型权重和关键配置增加 SHA256 校验；
- 没有发现内部路径、IP 或敏感数据；
- 没有提交大模型和运行产物。

扣分原因：

- ModelScope 默认 revision 使用可变的 `master`；
- 通配符下载范围大于哈希校验范围；
- manifest 未记录解析后的固定 revision。

### 8.3 是否符合最佳实践：16/20

优点：

- C++ 文件具备许可证头；
- 代码职责基本清楚；
- README 主流程完整；
- Commit 类型符合 Conventional Commits；
- Profile 与正式模型隔离。

扣分原因：

- 导出环境依赖未精确锁定；
- README 缺少 Golden 验证章节；
- `.gitignore` 与合并申请描述不一致；
- RK3572 Runtime 链接方式与仓库通用模式存在差异。

### 8.4 性能与资源利用效率：5/5

- 图片去重有效；
- 视觉模型使用 UINT8 输入；
- pooling 下沉到 NPU；
- FP16 中间数据减少内存和传输；
- 中间 Buffer 及时释放；
- Profile 默认关闭；
- 合并申请对 SigLIP 性能瓶颈的分析清晰。

### 8.5 Commit 信息的清晰性与准确性：5/5

主要 Commit：

```text
feat: add MiniCPM-RobotTrack RKNN3 deployment example
perf: optimize MiniCPM-RobotTrack runtime data path
fix: harden MiniCPM-RobotTrack deployment validation
```

Commit 信息能够准确表达功能新增、性能优化和验证加固，主线同步使用 Merge Commit，记录清晰。

### 8.6 总分

| 评分项 | 得分 |
|---|---:|
| 功能正确性与健壮性 | 34/40 |
| 安全性与潜在风险 | 27/30 |
| 最佳实践 | 16/20 |
| 性能与资源利用 | 5/5 |
| Commit 信息 | 5/5 |
| **总分** | **87/100** |

修复 Golden 判定、依赖锁定、模型 revision 和 README/.gitignore 后，预计可以提高到 94～96 分。

## 九、建议修复顺序

### 合并前建议完成

1. 为 Golden 增加阈值和失败返回值；
2. 锁定本次实际验证的 Python 导出环境；
3. 固定三个 ModelScope 模型 revision；
4. 在 README 增加完整 Golden 验证命令；
5. 补充 `.gitignore` 中的 output、debug 和日志规则。

### 可以后续优化

1. 统一 `--platform` 大小写；
2. 明确 RK3572 直接链接 Native Runtime 的原因；
3. 拆分较大的 `robot_track.cc`；
4. 在根目录中英文 README 的支持模型列表中增加 MiniCPM-RobotTrack；
5. 增加样例数据来源和第三方许可证说明；
6. 将板端测试日志保存为 MR 附件或 CI Artifact。

