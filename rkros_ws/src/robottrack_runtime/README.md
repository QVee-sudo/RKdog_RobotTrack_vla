# robottrack_runtime

常驻推理服务，职责：

- 进程启动一次性加载五段 RKNN 模型 + Tokenizer + 静态资源
- 接收内存图像（384x384）与指令 Token 快照
- 单一推理线程，队列深度 1，最新帧覆盖旧任务
- 31 帧历史环形缓存
- 发布带时间戳的 8 点轨迹与状态

第一版把 Instruction Manager 合并于此，后续再拆分。
