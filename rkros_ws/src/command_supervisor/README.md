# command_supervisor

安全与控制权仲裁，唯一向 /cmd_vel 发布：

- 优先级：急停/人工接管 > 手动GUI > VLA自动
- 图像/轨迹超时、NaN/Inf/越界、节点退出均停车
- 急停锁存与显式复位
