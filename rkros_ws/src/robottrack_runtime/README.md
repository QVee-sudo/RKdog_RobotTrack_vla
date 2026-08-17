# robottrack_runtime

VLA 自有的常驻流式 Runtime。ROS 层、控制器和安全监督器只依赖稳定的
`InferenceEngine` / `Trajectory` 契约；共享 `rknn3-model-zoo` 仅作为只读来源，
真实推理实现已按 Apache-2.0 许可和固定 commit 导入本包的 `vendor/` 边界。

## 数据契约

- 图像：订阅 `/rkros/vcam/image_raw`，接受任意正尺寸 `rgb8` / `bgr8` 及 padded step，
  以和离线 Golden 一致的 bicubic 规则转换为连续 384×384 RGB888。
- 指令：订阅 `/robottrack/instruction` 的 `version + text`。版本必须递增；同版本同文本
  命中缓存，同版本异文本和版本回退会被拒绝。
- 推理：单 worker 独占 Engine，pending image 深度为 1，新帧替换尚未执行的旧帧。
- 输出：仅在推理成功、8×3 数值有限并通过 Runtime 契约时发布
  `/robottrack/trajectory`。RKNN 原始轨迹会先以预测 P0 做刚体归一化，使 P0 精确为原点。
- 诊断：`/robottrack/runtime_status` 发布 backend、ready、最近拒绝原因和运行计数。

失败调用不推进 31 帧 coarse-feature 历史，trajectory sequence 也不会递增。

## 后端

`mock` 用于无硬件闭环测试。默认源码构建不链接 RKNN，选择 `rknn` 时会以
`rknn_unavailable` 明确 fail-closed，不产生轨迹。

板端构建显式启用 RKNN3：

```bash
colcon build --packages-select robottrack_runtime --cmake-args \
  -DROBOTTRACK_RUNTIME_ENABLE_RKNN=ON \
  -DROBOTTRACK_RKNN3_ROOT=/opt/rknn3-model-zoo/3rdparty/rknpu3 \
  -DROBOTTRACK_TOKENIZERS_CPP_ROOT=/opt/rknn3-model-zoo/3rdparty/tokenizers-cpp
```

配置阶段会检查 AArch64 RKNN3 动态库、头文件和 tokenizer 静态库；缺项直接失败。
五个模型、Tokenizer、Policy 常量、31 帧历史与 token cache 都由 Engine 生命周期持有，
不会逐帧重载。

## 模型目录

推荐部署布局：

```text
/opt/robottrack/model/
├── rk1828/
│   ├── dinov3_w8a16.rknn / .weight
│   ├── siglip_w8a16.rknn / .weight
│   ├── policy_adapter_fp.rknn / .weight
│   ├── policy_backbone_w8a16.rknn / .weight
│   └── policy_head_fp.rknn / .weight
└── policy/
    ├── tokenizer.json
    ├── token_embedding.f16.bin
    ├── history_markers.f32.bin
    ├── current_marker.f32.bin
    └── control_query.f32.bin
```

启动前可在仓库根目录校验模型：

```bash
(cd model/rk1828 && sha256sum -c ../rk1828.sha256)
```

真实板端一键组合入口：

```bash
ros2 launch robottrack_bringup hardware_vla.launch.py \
  rtsp_url:="rtsp://192.168.1.120:8554/test" \
  model_dir:=/opt/robottrack/model/rk1828 \
  policy_dir:=/opt/robottrack/model/policy
```

该入口仍让 supervisor 以 disabled/unsafe 启动，不会因节点启动自动放行运动。

## 尚需目标板验证

- RKNN3 Runtime 版本兼容、五模型 Golden 数值和重复运行方差；
- 实际 NPU 延迟、内存、长稳与 RTSP 断线恢复；
- 相机时间戳、Lite3 状态映射、悬空保护及低速实机运动。
