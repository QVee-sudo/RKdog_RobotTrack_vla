# MiniCPM-RobotTrack 代码审查报告（第二轮）

> 审查日期：2026-07-29  
> 审查分支：`feature/minicpm-robottrack`  
> 审查提交：`9ed05b59 fix: address MiniCPM-RobotTrack review findings`  
> 审查范围：`examples/MiniCPM_RobotTrack`  
> 参考文档：`D:\project\v1.0.5b10\合并申请说明.md`

## 一、审查结论

本版本已经解决第一轮审查中的大部分问题，整体评分可由 `87/100` 提高到约
`94/100`。

本轮确认完成的主要改进包括：

- Golden 功能已由“回归测试”准确调整为“数值比较”；
- README 已补充 Golden 生成、推送和板端比较流程；
- 新增经过验证的固定 Python 依赖版本；
- 三组 ModelScope 模型均固定到明确 commit；
- 模型下载列表、必需文件列表和 SHA256 列表已经保持一致；
- 所有 RKNN 转换入口均统一平台参数大小写；
- 非法平台和 RK3572 多核参数会在转换前直接拒绝；
- `.gitignore` 已覆盖 output、debug 和测试日志。

当前仍有两项建议在合并前处理：

1. RK3572 应链接公共 `librknn3_api.so`，不应直接链接后端
   `librknn3_api_native.so`；
2. RK3572 Native 模式不应读取或传递 `RKNN3_DEVICE_ID`。

当前审查建议为：

> **有条件通过：修正 RK3572 Runtime 接入方式后可以合并。**

## 二、主要问题

### P2：RK3572 直接链接后端库，偏离 RKNN3 公共 API 架构

涉及文件：

`examples/MiniCPM_RobotTrack/cpp/CMakeLists.txt`

当前代码首先设置：

```cmake
set(ROBOT_TRACK_RKNN_API ${LIBRKNNAPI})
```

随后在 RK3572 下将其替换为：

```cmake
set(ROBOT_TRACK_RKNN_API
    ${RKNN_API_LIB_DIR}/librknn3_api_native.so)
```

本次新增注释称：

```text
RK3572 must use the Native Runtime rather than the RK182X coprocessor
wrapper selected by the generic SDK variable.
```

该描述与仓库公共 Runtime 架构不一致。

Model Zoo 的 `3rdparty/CMakeLists.txt` 实际将 `${LIBRKNNAPI}` 设置为：

```text
librknn3_api.so
```

它是公共 RKNN3 API 库，不是 RK182X coprocessor wrapper。

平台后端由公共构建逻辑分别随安装包提供：

```text
RK3588/RK3576:
    librknn3_api.so
    librknn3_api_rkcp.so

RK3572:
    librknn3_api.so
    librknn3_api_native.so
```

RKNN3 Runtime 自带的 model/session 示例也统一链接：

```text
librknn3_api.so
```

Native 和 RKCP 库作为对应平台的后端随包安装，而不是由应用程序直接链接。

当前直接链接 `librknn3_api_native.so` 在 1.0.5b10 板端能够工作，但存在以下风险：

- 绕过公共 API 分发层；
- 应用直接绑定后端实现 ABI；
- 安装包中的 `librknn3_api.so` 变成未使用库；
- 与 Model Zoo 其他 Example 的 Runtime 接入方式不一致；
- 后续 SDK 更新时兼容风险更高。

建议继续链接公共 API：

```cmake
set(ROBOT_TRACK_RKNN_API ${LIBRKNNAPI})

if(ROBOT_TRACK_TARGET_SOC STREQUAL "rk3572")
    target_compile_definitions(
        ${PROJECT_NAME}
        PRIVATE ROBOT_TRACK_RKNN_NATIVE
    )
endif()
```

不需要在该 Example 中手动替换链接库。公共 `3rdparty/CMakeLists.txt` 已经负责在 RK3572
安装包中加入 `librknn3_api_native.so`。

### P2：RK3572 Native 仍可能使用 `RKNN3_DEVICE_ID`

涉及文件：

`examples/MiniCPM_RobotTrack/cpp/robot_track.cc`

当前 `selected_rknn_device_id()` 的执行顺序为：

```cpp
const char* configured = std::getenv("RKNN3_DEVICE_ID");
if (configured != nullptr && configured[0] != '\0') {
    return std::string(configured);
}

#if defined(ROBOT_TRACK_RKNN_NATIVE)
return std::string();
#endif
```

代码会先读取环境变量，之后才判断是否为 Native。

因此，如果 RK3572 shell 中存在遗留的：

```bash
export RKNN3_DEVICE_ID=...
```

程序仍然会把该设备 ID 传给 Native Runtime。

这与 README 中以下说明不完全一致：

```text
RK3572 使用 Native Runtime，不需要 RK182X 的 PCIe device ID。
```

在环境变量被污染的情况下，可能造成 RK3572 Runtime 初始化失败。

建议先判断 Native：

```cpp
const std::string& selected_rknn_device_id() {
    static const std::string device_id = []() {
#if defined(ROBOT_TRACK_RKNN_NATIVE)
        std::printf("[RKNN3] using on-chip Native NPU\n");
        return std::string();
#else
        const char* configured = std::getenv("RKNN3_DEVICE_ID");
        if (configured != nullptr && configured[0] != '\0') {
            std::printf(
                "[RKNN3] using RKNN3_DEVICE_ID=%s\n",
                configured
            );
            return std::string(configured);
        }

        // RKCP device enumeration...
#endif
    }();
    return device_id;
}
```

这样 RK3572 Native 模式就不会受 PCIe/RKCP 环境变量影响。

## 三、次要问题

### P3：第三方模型许可证提示仍不完整

模型下载脚本为了保证下载范围和哈希校验范围一致，删除了 DINOv3 的
`LICENSE.md` 和 README 下载项。

运行上没有问题，但官方 MiniCPM-RobotTrack 工程的 `THIRD_PARTY_NOTICES.md` 明确说明：

- MiniCPM4-0.5B 和 SigLIP 使用 Apache-2.0；
- DINOv3 使用独立的 DINOv3 License；
- 第三方模型、数据和资产不会被顶层 Apache-2.0 自动重新授权。

本次提交没有包含模型权重，因此这不是当前合并阻塞项。但作为公开 Model Zoo Example，
建议在 README 补充：

1. 示例图片和 JSONL 来自官方 `sim_data/sample`；
2. MiniCPM-RobotTrack、DINOv3 和 SigLIP 保留各自的上游许可证；
3. 用户下载、转换和分发模型时需要遵守对应条款。

### P3：建议保留板端测试原始证据

合并申请中给出了完整的精度和性能数据，但仓库中没有保存原始板端日志。这符合当前
`.gitignore` 设计，不属于代码问题。

建议在 GitLab MR 评论或附件中保留：

- SDK/Toolkit 版本；
- Runtime 和固件版本；
- 完整运行命令；
- RK1828 板端输出；
- RK3572 板端输出；
- Golden comparison 原始结果；
- 性能日志；
- Profile 关键输出。

这样后续 SDK 更新后能够判断性能或精度是否发生回退。

## 四、第一轮问题复核

| 第一轮问题 | 本轮结果 | 说明 |
|---|---|---|
| Golden 错误结果仍返回成功 | 已解决 | 功能改名为 Golden comparison，并明确不设置自动门限 |
| README 缺少 Golden 使用方法 | 已解决 | 已补充生成、推送和板端比较命令 |
| 导出依赖没有锁定 | 已解决 | 新增 Python 3.10.20 的固定依赖文件 |
| ModelScope 使用可变 `master` | 已解决 | 三个模型均固定到 40 位 commit |
| 下载范围大于哈希范围 | 已解决 | allow、required、SHA256 三组集合完全一致 |
| 平台参数大小写不统一 | 已解决 | 使用 `type=str.lower` |
| 非法平台没有及时拒绝 | 已解决 | 仅允许 `rk1828` 和 `rk3572` |
| RK3572 允许错误 Core 数 | 已解决 | 非 1 Core 参数直接报错 |
| output/debug/log 未忽略 | 已解决 | `.gitignore` 已补齐 |
| Native Runtime 链接方式缺少说明 | 部分解决 | 增加了注释，但注释与公共 Runtime 架构不一致 |

## 五、依赖环境复核

新增文件：

`examples/MiniCPM_RobotTrack/python/requirements-validated.txt`

内容为：

```text
# Validated with Python 3.10.20.
modelscope==1.38.1
numpy==1.23.5
Pillow==11.2.1
torch==2.6.0
transformers==4.56.2
safetensors==0.8.0
sentencepiece==0.2.2
onnx==1.18.0
onnxruntime==1.23.2
```

这些固定版本均落在 `requirements.txt` 声明的兼容范围内。

当前设计为：

```text
requirements.txt
    提供允许用户自行组合的兼容范围

requirements-validated.txt
    提供本次开发和验证使用的精确版本
```

README 也明确要求：

- 官方模型和 ONNX 导出使用独立 Python 环境；
- RKNN3 转换使用已安装 Toolkit 的另一套环境；
- 避免 NumPy、Transformers 等版本相互覆盖。

该问题已经闭环。

## 六、模型下载与资产校验复核

当前固定 revision：

```text
DINOv3:
2e601320d0545509ab03374e2f8707f303e1de7a

MiniCPM-RobotTrack:
228d9b568e95ba19c2ba387f2966f7b5229a17a4

SigLIP:
14524fa0f46c7b230670e7ba5821fff2faeb065f
```

静态检查确认：

```text
DINOv3:
allow_patterns == required_files == expected_sha256.keys()

MiniCPM-RobotTrack:
allow_patterns == required_files == expected_sha256.keys()

SigLIP:
allow_patterns == required_files == expected_sha256.keys()
```

Policy 下载范围已由通配符改为明确文件列表，包含：

```text
model.safetensors
config.json
configuration_minicpm.py
configuration_robottrack.py
modeling_minicpm.py
modeling_robottrack.py
added_tokens.json
special_tokens_map.json
tokenizer.json
tokenizer.model
tokenizer_config.json
```

每个文件均有对应 SHA256。

该设计能够防止：

- ModelScope `master` 更新导致模型静默变化；
- 未校验的额外 Python 文件参与远程代码加载；
- Tokenizer 文件不完整；
- 模型配置和权重版本不配套。

当前本地审查环境没有完整模型和 ModelScope 下载缓存，因此仍建议在干净目录执行一次：

```bash
python download_model.py \
    --model_dir /path/to/MiniCPM-Robot/MiniCPM-RobotTrack
```

确认三个固定 commit 可以下载、全部哈希通过，并保留生成的 manifest。

## 七、Golden comparison 复核

本轮将相关文本由：

```text
Golden regression
```

统一修改为：

```text
Golden comparison
```

这是合理修改。

当前功能定位为：

- 对同一条 JSONL 输入执行 PyTorch 和 RKNN3 推理；
- 输出 Cosine、MAE、RMSE、MaxAbs；
- 不设置通用自动门限；
- 不将精度数值不达标直接视为进程错误；
- 推理异常、shape 错误和文件错误仍返回失败。

README 已明确说明该功能只报告数值，不自动判断通过，因此不再存在“错误结果却声称回归成功”
的语义问题。

新增 README 命令能够完成：

1. 生成 `golden/trajectory.npy`；
2. 将 Golden 推送到板端；
3. 选择同一条 `stt.jsonl` 样例；
4. 在板端输出四项精度指标。

该问题已经闭环。

## 八、平台参数复核

以下四个入口均已使用：

```python
type=str.lower
choices=("rk1828", "rk3572")
```

涉及：

```text
python/export_rknn.py
python/convert_vision_rknn.py
python/policy/convert_backbone_rknn.py
python/policy/convert_component_rknn.py
```

静态参数测试结果：

```text
--platform RK3572
    标准化为 rk3572

--platform invalid
    argparse 直接拒绝

--platform RK3572 --core_num 8
    直接拒绝，返回退出码 2
```

因此，不会再生成 `model/RK3572` 与 CMake 查找 `model/rk3572` 不一致的问题。

## 九、代码与仓库检查结果

本轮完成的只读检查包括：

- Git 工作区状态；
- 新提交及变更范围；
- `origin/master...HEAD` 差异；
- `git diff --check`；
- Python AST 语法解析；
- Python 平台参数解析；
- ModelScope revision 格式；
- 下载列表与哈希列表集合比较；
- JSONL 语法及图片引用；
- `.gitignore` 生效情况；
- 本地路径、主机名和内部 IP 泄漏；
- Runtime 公共库及后端库的 CMake 接入方式；
- Golden 普通运行路径和 README 命令。

检查结果：

```text
工作区状态：干净
新增修复提交：9ed05b59
git diff --check：通过
Python 文件：12 个
Python AST 错误：0
平台入口：4 个，全部完成大小写标准化
非法平台：正确拒绝
RK3572 非 1 Core：正确拒绝
模型资产：3 组，全部固定 commit
allow/required/SHA256：三组全部一致
JSONL：6 条，全部有效
图片引用：全部存在
RKNN/ONNX/weight/Golden：未提交
测试日志和输出目录：已忽略
本地路径和内部 IP：未发现
```

由于当前环境没有完整模型、RKNN3 Toolkit、交叉编译器和目标板，本轮没有重新执行：

- ModelScope 完整模型下载；
- ONNX 导出；
- RKNN3 转换；
- Linux/aarch64 编译；
- RK3588 + RK1828 板端推理；
- RK3572 板端推理；
- 精度和性能数据复测。

## 十、冗余与调试代码复核

本轮没有新增无意义脚本、临时测试程序或重复推理逻辑。

以下内容仍具有明确用途：

| 内容 | 结论 | 用途 |
|---|---|---|
| `generate_golden.py` | 保留 | 生成 PyTorch 参考张量和轨迹 |
| debug tensor 输出 | 保留 | 定位模型分段及中间张量偏差 |
| Profile 动态 API | 保留 | 分析逐算子耗时、周期和带宽 |
| 转换报告 JSON | 保留 | 记录 Toolkit、量化方式和 I/O 契约 |
| 固定 revision 与 manifest | 保留 | 保证模型资产可追踪 |
| `requirements-validated.txt` | 保留 | 复现本次验证环境 |

旧的 CPU/FP32 重复推理路径仍保持删除状态。

## 十一、GitLab Auto Review 评分

### 11.1 功能实现的正确性与健壮性：38/40

优点：

- RK1828 和 RK3572 双平台流程完整；
- 五模型 I/O dtype 检查清楚；
- Golden 与普通运行共用正式 FP16 推理链；
- 平台和 Core 参数检查已闭环；
- 固定 revision 和依赖增强了复现能力。

扣分原因：

- RK3572 Native 仍可能读取遗留的 `RKNN3_DEVICE_ID`；
- 当前 Runtime 直接链接后端库，存在后续 SDK 兼容风险。

### 11.2 安全性与潜在风险：29/30

优点：

- 三组模型固定 commit；
- 权重、配置、模型代码和 Tokenizer 均校验 SHA256；
- 下载范围和校验范围完全一致；
- JSONL 图片路径有 data root 越界保护；
- 没有敏感信息和内部路径泄漏；
- 模型及运行产物没有提交。

扣分原因：

- 第三方模型许可证提示仍可补充。

### 11.3 是否符合最佳实践：17/20

优点：

- 固定环境和兼容环境分开；
- Profile 与正式模型目录隔离；
- README 已覆盖完整 Golden 流程；
- Commit 信息清晰；
- `.gitignore` 已补齐；
- 平台参数统一。

扣分原因：

- RK3572 应链接公共 API，而不是直接链接 Native 后端；
- 新增 Runtime 注释对 `${LIBRKNNAPI}` 的描述不准确；
- 样例数据来源和第三方许可证可以补充。

### 11.4 性能与资源利用效率：5/5

- 使用 UINT8 视觉输入；
- pooling 下沉到 NPU；
- 使用 FP16 中间数据；
- 图片去重和视觉结果复用；
- 大 Buffer 及时释放；
- Profile 默认关闭；
- 合并申请中的主要性能瓶颈分析清晰。

### 11.5 Commit 信息的清晰性与准确性：5/5

新增提交：

```text
fix: address MiniCPM-RobotTrack review findings
```

Commit 能准确描述本轮依赖、下载、文档、平台参数和忽略规则修复。

### 11.6 总分

| 评分项 | 得分 |
|---|---:|
| 功能正确性与健壮性 | 38/40 |
| 安全性与潜在风险 | 29/30 |
| 最佳实践 | 17/20 |
| 性能与资源利用 | 5/5 |
| Commit 信息 | 5/5 |
| **总分** | **94/100** |

## 十二、建议处理顺序

### 合并前建议完成

1. RK3572 恢复链接公共 `${LIBRKNNAPI}`；
2. 修改 CMake 中关于 `${LIBRKNNAPI}` 的不准确注释；
3. Native 模式在读取 `RKNN3_DEVICE_ID` 前直接返回空设备 ID；
4. 在干净目录验证三个固定 ModelScope revision 能下载并通过 SHA256。

### 可作为后续改进

1. README 增加第三方模型许可证提示；
2. README 注明样例数据来自官方 `sim_data/sample`；
3. 将板端测试日志保存为 MR 附件或 CI Artifact；
4. 后续可将较大的 `robot_track.cc` 按 Runtime、Policy、Golden 和 Profile 拆分；
5. 在根目录中英文 README 的支持模型列表中增加 MiniCPM-RobotTrack。

