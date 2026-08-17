# model 引用

本目录不放模型权重，只记录来源。

## MiniCPM-RobotTrack（机器狗 VLA 前身）

- 模型/Demo 源码：`D:\project\v1.0.5b10\rknn3-model-zoo\examples\MiniCPM_RobotTrack`
  - `python/`：导出与离线 Demo
  - `cpp/`：板端后处理
  - `data/`：样例输入

## 需要补齐的部署产物（见部署方案 §4.1）

- 匹配平台的五段 `.rknn` / `.weight`
- Tokenizer、Embedding、Marker、Control Query
- 匹配转换工具版本的 RKNN3 Runtime
