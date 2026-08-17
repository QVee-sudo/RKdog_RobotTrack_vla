# 图像采集时刻；frame_id 必须为 base_link。
std_msgs/Header header

# 推理完成时刻，用于计算结果年龄和推理时延。
builtin_interfaces/Time result_stamp

# 相邻点名义时间间隔，单位为秒。
# 首版契约固定为 0.1 秒。
float64 dt

# 固定 8 个累计局部位姿点，顺序为 P0..P7；P0 必须为原点。
TrajectoryPoint[8] points

# 单次推理耗时，单位为秒。
float64 inference_sec

uint64 sequence_id
uint64 instruction_version
