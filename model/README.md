# model 资产

本目录是 VLA 工作空间自己的模型资产根目录。下载权重、ONNX、Golden 数据以及
RKNN 导出产物均由仓库根目录的 `.gitignore` 排除，不提交到 Git；本文件只记录
可复现的来源和目录约定。

## MiniCPM-RobotTrack（机器狗 VLA 前身）

- 模型/Demo 源码：`D:\project\v1.0.5b10\rknn3-model-zoo\examples\MiniCPM_RobotTrack`
  - `python/`：导出与离线 Demo
  - `cpp/`：板端后处理
  - `data/`：样例输入

## 本地目录约定

```text
model/
├── minicpm_robot_track/  # ModelScope 固定 revision 的三组原始模型
├── dino/                 # DINOv3 ONNX 中间产物
├── siglip/               # SigLIP ONNX 中间产物
├── policy/               # Policy ONNX、Tokenizer/Embedding 等产物
├── golden/               # 转换前后的对照输入输出
├── rk1828/               # RK3588 + RK1828 正式五模型
└── rk3572/               # RK3572 Native 正式五模型（如需）
```

原始模型下载使用 b10 Example 的 `python/download_model.py`，固定三组 ModelScope
revision 并逐文件校验 SHA256。当前主目标平台为 `rk1828`。

## 2026-08-17 本地资产状态

- 原始模型：已从 ModelScope 下载，合计 `4,537,776,762` 字节，并通过下载脚本的
  逐文件 SHA256 校验。
  - DINO：`facebook/dinov3-vits16-pretrain-lvd1689m@2e601320d0545509ab03374e2f8707f303e1de7a`
  - Policy：`OpenBMB/MiniCPM-RobotTrack@228d9b568e95ba19c2ba387f2966f7b5229a17a4`
  - SigLIP：`google/siglip-so400m-patch14-384@14524fa0f46c7b230670e7ba5821fff2faeb065f`
- ONNX/Golden：已用 Python 3.10、PyTorch `2.6.0+cpu`、Transformers `4.56.2`
  完整导出并通过 Example 自带数值验证。验证环境还需补装与 Torch 2.6 对应的
  `torchvision==0.21.0+cpu`；原 `requirements-validated.txt` 未列出该依赖。
- RK1828：已用 RKNN3 Toolkit `1.0.5b10`、8 Core 配置导出五模型及配套
  `.weight`，共 `976,262,080` 字节。完整校验值见 `rk1828.sha256`，每个模型的
  Simulator 报告位于本地 `rk1828/*.validation.json`。
- Policy 辅助资产：Tokenizer、FP16 Token Embedding、History/Current Marker 和
  Control Query 已生成在本地 `policy/`。
- 两套持久化工具环境分别位于 `.venv-export/` 和 `.venv-rknn/`，两者均由 Git
  忽略，避免 PyTorch 与 RKNN Toolkit 的 NumPy 依赖相互覆盖。

## 仍待完成（见部署方案 §4.1）

- 将五模型和 Policy 辅助资产接入 VLA 自有的常驻 RKNN Engine；当前 ROS Runtime
  中的 `rknn` backend 仍是 fail-closed 占位实现。
- 整理 RKNN3 Runtime `1.0.5b10` 与 ROS 2 安装包，不从共享 Model Zoo 运行生产服务。
- 取得 RK3588 + RK1828 后验证固件/Runtime 匹配、五模型加载、板端 Golden、连续帧
  推理、内存释放与冷启动/常驻性能。
