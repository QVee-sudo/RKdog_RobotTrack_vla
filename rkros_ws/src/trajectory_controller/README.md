# trajectory_controller

20~50Hz 定时运行，把低频局部轨迹转换为 cmd_vel_raw：

- V0：P1~P4 平均速度
- 有限值检查 -> 死区 -> 低速限幅 -> 加速度限制 -> EMA
- 轨迹年龄超时停车

详见部署方案 §10。
