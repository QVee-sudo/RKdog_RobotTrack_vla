# MiniCPM-RobotTrack × RKROS 机器狗部署方案

> 目标：在机器狗感知计算平台常驻运行 MiniCPM-RobotTrack，接入机载摄像头、文本/语音指令和 Windows GUI，将模型输出的局部轨迹安全地转换为 Lite3 可执行的 `/cmd_vel`。

## 1. 项目定位

MiniCPM-RobotTrack 在系统中承担的是视觉语言局部轨迹生成，而不是机器狗底层运动控制。

```text
MiniCPM-RobotTrack：看见环境、理解指令、生成短时局部参考轨迹
轨迹控制器：将低频参考轨迹转换为连续速度指令
Lite3运动主机：完成步态、关节、姿态稳定和机体运动
```

本项目不直接运行原始离线 Demo，也不把 8 个 waypoint 转成 `MoveRobot.action`。原始 Demo 只作为模型导出、板端推理实现和数值验证的基础。

## 2. 总体架构

```mermaid
flowchart LR
    subgraph WIN[Windows 交互端]
        GUI[GUI]
        MIC[麦克风]
        ASR[语音识别]
        MIC --> ASR
        ASR --> GUI
    end

    subgraph BOARD[机器狗感知计算平台]
        VCAM[rkros_vcam<br/>RTSP取流]
        IM[Instruction Manager<br/>指令与Token缓存]
        VLA[RobotTrack Runtime<br/>RKNN模型常驻]
        TM[Trajectory Manager<br/>低频轨迹更新]
        CTRL[Trajectory Controller<br/>20～50 Hz]
        SAFE[Command Supervisor<br/>安全与控制权仲裁]

        VCAM -->|图像/时间戳| VLA
        IM -->|Token快照| VLA
        VLA -->|8×x,y,yaw| TM
        TM --> CTRL
        CTRL -->|cmd_vel_raw| SAFE
    end

    GUI <-->|指令/状态/图像/轨迹| BOARD
    ODOM[/leg_odom2 + IMU] --> CTRL
    SENSOR[超声波/急停/模式状态] --> SAFE
    SAFE -->|/cmd_vel| TRANSFER[jetson2motion]
    TRANSFER -->|UDP| DOG[Lite3运动主机]
```

### 2.1 部署原则

| 原则 | 说明 |
|---|---|
| 模型常驻 | RKNN Context、Tokenizer 和 Policy 静态资源只初始化一次 |
| 最新数据优先 | 推理忙时覆盖旧图像，不建立无限推理队列 |
| 推理与控制解耦 | VLA 低频更新轨迹，控制器高频执行 |
| 指令事件驱动 | 文本变化时才重新 Tokenize，普通帧复用 Token |
| 安全独立 | GUI 或 VLA 断线时，板端必须自行停车 |
| 单一控制出口 | 只有 Command Supervisor 可以向最终 `/cmd_vel` 发布 |

## 3. 机器职责

| 机器 | 职责 | 说明 |
|---|---|---|
| Windows 本机 | GUI、语音输入、指令管理、状态显示、前期开发 | 不承担实时安全控制 |
| Ubuntu 22.04 工作机 | ROS/RKROS 构建、交叉编译、部署与调试 | 作为主要开发构建环境 |
| 感知计算平台 | 摄像头、VLA常驻推理、轨迹控制、安全仲裁 | GUI断线后仍须安全运行 |
| Lite3运动主机 | UDP指令接收、步态与关节控制 | 复用现有 SDK，不修改底层算法 |
| `sdk-175` | Gerrit 源码拉取、集中存放和移交 | 不作为目标 ROS 构建环境 |

## 4. 已有工程基础

| 资源 | 本地位置 | 可复用内容 |
|---|---|---|
| MiniCPM-RobotTrack Demo | `D:\project\v1.0.5b10\rknn3-model-zoo\examples\MiniCPM_RobotTrack` | RKNN模型链、Tokenizer、图像预处理、轨迹输出 |
| RKROS SDK | `D:\project\rkros_check\rkros_demos` | Lite3控制示例及其他 ROS Demo |
| Lite3 ROS通信 | `rkros_demos\rkros_dog_demo\Lite3_ROS` | `/cmd_vel`、UDP、odom、IMU、Action |
| 原机器狗跟随节点 | `rkros_demos\rkros_dog_demo\rkros_dog` | 控制参数和人工/自动流程参考 |
| 摄像头包 | `D:\project\rkros_check\rkros_vcam` | RTSP取流和 ROS 图像发布 |
| RKROS消息包 | `D:\project\rkros_check\rkros_msgs` | robot/vision/asr/dmabuf/zcopy 消息 |
| `rkros_botsort` | `D:\project\rkros_check\rkros_botsort` | 可选目标检测跟踪，不是 VLA 首版依赖 |

### 4.1 仍需补齐的部署产物

| 产物 | 用途 |
|---|---|
| 匹配平台的完整 `.rknn` / `.weight` | 五段模型常驻推理 |
| Tokenizer、Embedding、Marker、Control Query | Policy 输入构建 |
| 匹配转换工具版本的 RKNN3 Runtime | 板端模型加载与执行 |
| ROS 2 Humble / RKROS underlay | 编译和运行 ROS 节点 |
| GUI 与板端通信协议 | 指令、状态、参数、图像和轨迹传输 |
| ASR实现及模型 | 将语音转换为文本，不直接修改 RobotTrack |

## 5. 模型输出契约

当前仓库代码已经确认：

| 项目 | 结论 |
|---|---|
| 输出 Shape | `[1,8,3]`，共 24 个 FP16/FP32 数值 |
| 三个分量 | README 定义为 `[x,y,yaw]` |
| 输出缩放 | ONNX 导出 Head 时已经乘 `output_scale` |
| C++ 后处理 | 仅执行 FP16 → FP32，没有坐标或单位变换 |
| `valid_mask` | 数据标签字段，不是模型输出 |
| `dt` | 不包含在 RKNN 输出中，控制侧必须配置 |
| 第0点强制归零 | 模型代码没有强制，不能依赖预测值精确为零 |

导出过程已经包含反归一化：

```python
trajectory = trajectory_head(control_hidden) * output_scale
```

控制节点不能再次乘 `output_scale`。

### 5.1 当前时间索引假设

仓库标签均表现为：

```text
point[0] ≈ 当前参考原点
point[1] = 第一个未来点
...
point[7] = 最后一个未来点
```

若模型训练契约确认为 `dt=0.1 s`：

| 数组索引 | 时间 |
|---:|---:|
| 0 | 0.0 s |
| 1 | 0.1 s |
| 2 | 0.2 s |
| 7 | 0.7 s |

控制器应忽略 `point[0]`，从索引 1 开始使用。

### 5.2 上机前必须锁定的协议

以下内容不能仅凭 RKNN Demo 完全证明，必须通过模型提供方说明、训练配置或受控实验确认：

- `x/y` 是否为米，`yaw` 是否为弧度；
- 坐标系是否为生成轨迹时刻的机器人局部坐标系；
- `x` 前向、`y` 左向、`yaw` 左转为正是否成立；
- 轨迹是累计相对位姿还是逐步增量；
- 当前模型检查点的 `dt` 和历史帧采样周期；
- 模型输出点 0 的预期约束。

建议形成独立配置：

```yaml
trajectory_frame: base_link
trajectory_dt: 0.1
trajectory_is_cumulative: true
point0_is_origin: true
x_forward_positive: true
y_left_positive: true
yaw_left_positive: true
```

## 6. RobotTrack 常驻推理服务

### 6.1 原始 Demo 生命周期

```mermaid
flowchart LR
    A[启动进程] --> B[加载5个RKNN模型]
    B --> C[加载Tokenizer和静态资源]
    C --> D[读取JSONL/JPG]
    D --> E[推理]
    E --> F[保存NPY]
    F --> G[退出]
```

### 6.2 部署目标生命周期

```cpp
RobotTrackRuntime runtime;

runtime.init(model_dir);           // 进程启动时一次
runtime.set_instruction(text);     // 指令变化时更新Token缓存
runtime.push_frame(image, stamp);  // 持续接收内存图像
runtime.infer_latest();            // 使用最新历史窗口推理
runtime.shutdown();                // 进程退出时释放资源
```

常驻内容：

- DINO、SigLIP、Policy Adapter、Policy Backbone、Trajectory Head；
- Tokenizer 和 Token Embedding；
- History Marker、Current Marker、Control Query；
- 31 帧历史环形缓存；
- 当前指令 Token、Attention Mask 和版本号；
- 可复用的输入输出 Buffer。

### 6.3 并发结构

```mermaid
flowchart TD
    CAM[相机线程] -->|只保留最新帧| BUF[历史帧环形缓存]
    TXT[指令线程] -->|文本改变才Tokenize| TOK[Token快照]
    BUF --> INF[单一推理线程]
    TOK --> INF
    INF -->|原子覆盖| TRAJ[最新轨迹快照]
    TRAJ --> TIMER[20～50 Hz控制Timer]
```

约束：

- 同一套 RKNN Context 同时只允许一个推理任务；
- 相机 30 FPS 不等于历史帧必须 30 FPS 采样；
- 历史 31 帧按训练时序采样，采样周期必须确认；
- 推理队列深度保持为 1，新输入覆盖未执行的旧任务；
- 轨迹必须携带原始图像时间戳、完成时间和推理耗时。

## 7. 文本、语音与指令管理

### 7.1 输入链路

```text
键盘/GUI文本 ───────────────┐
                            ├→ Instruction Manager → Tokenizer → RobotTrack
麦克风 → ASR → 识别文本 ───┘
```

ASR只负责语音转文本，不直接生成或操作模型 Token。

### 7.2 指令分类

| 类型 | 示例 | 去向 |
|---|---|---|
| VLA语义指令 | “跟随穿红衣服的人” | RobotTrack Tokenizer |
| 运行控制 | “开始跟随”“暂停” | Runtime/Supervisor状态机 |
| 安全指令 | “停止”“急停” | 直接进入 Supervisor，禁止等待VLA推理 |
| 机器狗动作 | “站立”“趴下” | 可选动作接口，不进入轨迹模型 |

指令更新采用版本号：

```text
instruction_text
instruction_version
token_snapshot
received_timestamp
source = GUI / ASR / local
```

## 8. Windows GUI

GUI是交互和观测端，不是实时控制或安全链路的一部分。

### 8.1 建议功能

| 页面/区域 | 内容 |
|---|---|
| 视频 | 实时画面、目标状态、预测轨迹叠加 |
| 指令 | 文本输入、语音识别结果、当前生效指令 |
| 控制 | 启动、暂停、自动/手动、普通停止、急停 |
| 轨迹 | 8点曲线、坐标数值、轨迹年龄和更新率 |
| 运动 | `vx/vy/wz`、odom、IMU、机器人状态 |
| 性能 | 预处理、推理、控制延迟、CPU/NPU/内存 |
| 参数 | 限速、平滑、超时、控制策略选择 |
| 日志 | 事件、异常、指令变更和运行记录 |

### 8.2 连接原则

- GUI断线不影响板端停车看门狗；
- GUI只发送期望状态，不持续发送维持安全的心跳命令；
- 急停状态需要板端锁存，由明确复位操作解除；
- 视频可采用独立低延迟流，控制状态使用 ROS 2、WebSocket 或 TCP；
- 第一版优先固定一种连接方式，避免同时维护多套协议。

## 9. ROS节点与软件包划分

推荐新增独立工作区组件，不把 VLA 算法塞进 `jetson2motion`。

```text
rkros_ws/src/
├── rkros_vcam/                       # 已有：RTSP取流
├── transfer/                         # 已有：Twist → UDP
├── transfer_interfaces/              # 已有
├── robottrack_interfaces/            # 新增：消息/服务定义
├── robottrack_runtime/               # 新增：常驻RKNN推理
├── trajectory_controller/            # 新增：轨迹到速度
├── command_supervisor/                # 新增：安全和控制权仲裁
└── robottrack_bringup/                # 新增：launch与配置
```

第一版可以把 `Instruction Manager` 合并到 `robottrack_runtime`，待语音和 GUI 稳定后再拆分。

### 9.1 建议接口

| 方向 | Topic/Service | 类型/建议类型 | 说明 |
|---|---|---|---|
| 输入 | `/rkros/vcam/image_raw` | `sensor_msgs/msg/Image` | 机器狗图像 |
| 输入 | `/robottrack/instruction` | 自定义消息或 Service | 文本、版本和来源 |
| 输入 | `/robottrack/enable` | Service | 启停自动控制 |
| 输入 | `/robottrack/emergency_stop` | Service/Topic | 高优先级安全输入 |
| 输入 | `/leg_odom2` | `nav_msgs/msg/Odometry` | 后续闭环控制 |
| 输入 | `/imu/data` | `sensor_msgs/msg/Imu` | 状态与角速度反馈 |
| 输出 | `/robottrack/trajectory` | 自定义 `Trajectory` | 8点、dt、时间戳、frame |
| 输出 | `/robottrack/cmd_vel_raw` | `geometry_msgs/msg/Twist` | 未仲裁控制量 |
| 输出 | `/robottrack/status` | 自定义状态消息 | 模型、指令、控制和异常状态 |
| 输出 | `/robottrack/debug_image` | `sensor_msgs/msg/Image` | GUI可选调试画面 |
| 最终输出 | `/cmd_vel` | `geometry_msgs/msg/Twist` | 只由Supervisor发布 |

建议的轨迹消息至少包含：

```text
std_msgs/Header header                 # 图像采集时刻，frame_id=base_link
builtin_interfaces/Time result_stamp   # 推理完成时刻
float64 dt                             # 首版固定 0.1 s
TrajectoryPoint[8] points              # 固定 8 点，P0 为原点
float64 inference_sec                  # 单次推理耗时，单位为秒
uint64 sequence_id
uint64 instruction_version
```

`TrajectoryPoint` 固定使用 `float64 x/y/yaw`；`x/y` 单位为米，`yaw` 单位为弧度，
方向遵循 `base_link` 下 `x` 前、`y` 左、左转为正。首版只定稿轨迹消息；
Instruction、Status、Enable 和 EmergencyStop 接口在对应功能任务中补充。

## 10. 轨迹控制方案

RobotTrack输出低频局部参考轨迹，控制节点以 20～50 Hz 连续运行。

### 10.1 V0：最小可运行控制

首版暂时：

```text
linear.y = 0
```

若轨迹为累计位姿，某点 `Pi=[xi,yi,yawi]` 的时间为 `Ti=i·dt`：

```text
vx_i = xi / Ti
wz_i = yawi / Ti
```

为降低单点噪声，可先用 P1～P4 的平均速度：

```text
vx = Kv   × mean(xi / Ti),   i=1..4
wz = Kpsi × mean(yawi / Ti), i=1..4
```

然后依次执行：

```text
有限值检查 → 死区 → 低速限幅 → 加速度限制 → EMA → Supervisor
```

### 10.2 低频推理与高频控制

```mermaid
sequenceDiagram
    participant C as Camera
    participant V as VLA约3Hz
    participant T as Trajectory Manager
    participant R as Controller 20Hz
    participant S as Supervisor

    C->>V: 最新图像窗口
    V->>T: 新轨迹+图像时间戳
    loop 每50ms
        R->>T: 读取最新轨迹快照
        R->>S: cmd_vel_raw
        S->>S: 年龄/状态/限幅检查
    end
    V->>T: 新轨迹原子覆盖旧轨迹
```

不能简单依据“推理周期约 0.33 s”就固定选择 P3：如果推理耗时已经接近 0.33 s，P3 到达控制器时也可能过期。控制策略必须使用从图像采集时刻计算的轨迹年龄。

### 10.3 V1：轻量局部轨迹跟踪

完成坐标和单位验证后，可以引入横向几何项：

```text
alpha = atan2(yk, xk)

vx = Kv × xk / Tk
wz = Kpsi × yawk / Tk + Ky × alpha
```

此时仍不需要完整 Local Planner，也不急于引入 MPC、Pure Pursuit 或 Stanley。先用记录数据评估简单控制是否足够。

### 10.4 V2：odom闭环轨迹跟踪

```text
新轨迹：base_link(t0)下的8点
             ↓ 使用t0的odom pose
固定为odom坐标系目标
             ↓
当前odom → base_link持续反馈
             ↓
计算当前位置/航向相对轨迹误差
             ↓
20～50Hz闭环速度控制
```

下一条 VLA 轨迹到达后，使用新轨迹覆盖旧轨迹，形成滚动局部规划和跟踪。

## 11. Lite3 控制接口

现有 `/cmd_vel → jetson2motion → UDP → Lite3` 链路可直接复用。

| 字段 | ROS方向 | 单位 | SDK最终限幅 |
|---|---|---|---:|
| `linear.x` | 向前为正 | m/s | `[-1.0,1.0]` |
| `linear.y` | 向左为正 | m/s | `[-0.5,0.5]` |
| `angular.z` | 左转为正 | rad/s | `[-1.5,1.5]` |

`jetson2motion` 在转换为 Lite3 私有协议时已经对 `angular.z` 取反。上层控制器继续按照 ROS 左转为正规则发布，不能再次取反。

部署初期应使用远低于 SDK 上限的控制限幅，例如通过 YAML 配置，并在架空/牵引保护测试后逐步提高。

## 12. odom与TF现状

### 12.1 可用反馈

| Topic | 类型 | 内容 |
|---|---|---|
| `/leg_odom` | `PoseWithCovarianceStamped` | 世界位置和姿态 |
| `/leg_odom2` | `nav_msgs/Odometry` | 位姿、机体线速度和偏航角速度 |
| `/imu/data` | `sensor_msgs/Imu` | 姿态、角速度、加速度 |

### 12.2 当前缺陷

- `/leg_odom2.header.frame_id` 和 `child_frame_id` 没有设置；
- `odom → base_link` Transform 已构造，但 `sendTransform()` 被注释；
- `base_link → camera/vcam` 静态外参没有在当前工程发布；
- `rpy_vel` 直接写入 ROS 角速度，原始协议单位需要实机确认；
- 当前时间戳使用 steady clock，跨节点时间语义需要统一检查。

因此：

```text
V0可以不依赖TF
V1可选择只使用速度反馈
V2前必须补齐frame、TF和单位验证
```

## 13. Command Supervisor与安全设计

```mermaid
flowchart TD
    A[VLA cmd_vel_raw] --> M[控制权仲裁]
    B[GUI手动控制] --> M
    C[原rkros_dog控制] --> M
    D[急停/APP人工接管] --> M
    M --> Q{所有安全条件满足?}
    Q -- 是 --> V[限幅后的 /cmd_vel]
    Q -- 否 --> Z[持续零速度]
```

### 13.1 建议优先级

```text
急停/人工接管
    > 手动GUI
    > VLA自动控制
    > 其他自动节点
```

### 13.2 必须实现的安全条件

- 图像超时停车；
- 轨迹超时停车；
- 模型异常、NaN/Inf、越界值停车；
- GUI断线不解除板端安全控制；
- 节点退出和模式切换发布零速度；
- 急停锁存与显式复位；
- `/cmd_vel` 自动发布者唯一；
- 机器人状态不允许运动时拒绝非零命令；
- 可选复用前向超声波进行硬安全制动。

原 `rkros_dog_node` 同样会发布 `/cmd_vel`。部署 RobotTrack 自动控制时，必须关闭其跟随发布或改为向 Supervisor 的独立输入话题发布。

## 14. 摄像头接入

现有启动方式：

```bash
ros2 run rkros_vcam rkros_vcam --ros-args \
  -p image_dir:="rtsp://192.168.1.120:8554/test" \
  -p width:=1280 \
  -p height:=720 \
  -p pub_fps:=30.0 \
  -p topic:="/rkros/vcam/image_raw:rgb:sensor"
```

复合参数含义：

```text
/rkros/vcam/image_raw : rgb : sensor
实际Topic                 格式   sensor_msgs/Image
```

RobotTrack Runtime 已直接接收内存图像：任意正尺寸 `rgb8`/`bgr8` 会按离线 Golden
一致的 bicubic 规则缩放到 `384×384`，不经过 JPEG 或临时文件。

目标系统需具备 GStreamer、`gstreamer-app`、`gstreamer-video` 和 Rockchip `mppvideodec`。现有 RTSP 管线为：

```text
rtspsrc → rtph264depay → h264parse → mppvideodec
        → NV12 → videoconvert → BGR → appsink
```

板端完整组合入口：

```bash
ros2 launch robottrack_bringup hardware_vla.launch.py \
  rtsp_url:="rtsp://192.168.1.120:8554/test" \
  model_dir:=/opt/robottrack/model/rk1828 \
  policy_dir:=/opt/robottrack/model/policy
```

该 launch 启动后 supervisor 仍为 disabled/unsafe，不会自动放行运动。

## 15. 推荐配置结构

```yaml
robottrack_runtime:
  engine_backend: rknn
  model_dir: /opt/robottrack/model/rk1828
  policy_dir: /opt/robottrack/model/policy
  dino_core_mask: 255
  siglip_core_mask: 255
  policy_core_mask: 255
  image_topic: /rkros/vcam/image_raw
  max_image_age_sec: 1.0
  trajectory_dt_sec: 0.1

trajectory_controller:
  control_rate: 20.0
  lookahead_min_dis: 0.10       # 连续折线上的最低前视距离
  lookahead_max_dis: 0.20       # 随速度增加后的上限
  lookahead_time_gain: 0.50     # lookahead=min+|vx|*gain
  max_speed: 0.10              # 初次上机保守值
  max_yaw_rate_deg: 11.4591559 # 0.20 rad/s
  trajectory_timeout: 0.50
  ema_alpha: 0.3

command_supervisor:
  publish_rate_hz: 20.0
  command_timeout: 0.20
  max_linear_x: 0.10
  max_linear_y: 0.0
  max_angular_z: 0.20
```

数值仅作为首次架空测试的保守起点，必须由实机验证确定。

## 16. 分阶段部署计划

| 阶段 | 内容 | 通过条件 |
|---|---|---|
| D0 契约确认 | 锁定平台、模型、坐标、单位、dt、历史采样周期 | 输出协议形成配置和记录 |
| D1 原模型验证 | 板端运行离线样本和 Golden 对比 | `[1,8,3]` 数值误差合格 |
| D2 常驻Runtime | 模型初始化一次，内存图像连续推理 | 长时间运行稳定、无任务积压 |
| D3 ROS轨迹 | 发布带时间戳的轨迹和状态 | GUI可显示、可录包回放 |
| D4 V0控制仿真 | 录包输入，不连接运动主机 | 速度方向、限幅、超时正确 |
| D5 架空联调 | 接通 `jetson2motion`，机器狗架空/保护 | 转向符号、停止和接管正确 |
| D6 低速实机 | 空旷场地、牵引保护 | 直行、转弯、停车稳定 |
| D7 V1闭环 | 加入轨迹几何项和速度反馈 | 比V0更平稳且无振荡 |
| D8 GUI/语音 | 指令、监控、急停和参数界面 | 断线安全、指令版本一致 |
| D9 稳定性 | 断流、断网、重启、长时间运行 | 不失控、无明显资源泄漏 |
| D10 V2轨迹跟踪 | 补齐TF后加入odom坐标闭环 | 旧轨迹执行期间误差可收敛 |

## 17. 验收与记录项

| 类别 | 记录内容 |
|---|---|
| 模型 | 初始化、预处理、推理、总延迟、更新率、NPU/内存 |
| 时序 | 图像年龄、轨迹年龄、控制周期、丢帧和覆盖次数 |
| 轨迹 | 数值范围、点0偏差、连续性、坐标方向、异常比例 |
| 控制 | `vx/wz`、限幅、加速度、EMA、停车响应时间 |
| 状态 | odom、IMU、机器人模式、超声波和控制权来源 |
| 交互 | 文本版本、ASR结果、GUI连接和命令响应时间 |
| 安全 | 断流、断网、节点崩溃、急停、人工接管 |
| 稳定性 | 长时间运行内存、温度、CPU/NPU、网络恢复 |

建议所有关键消息支持 rosbag2 记录，使轨迹控制和参数调节可以离线复现。

## 18. 当前推荐落地顺序

```mermaid
flowchart LR
    A[锁定模型输出契约] --> B[验证原RKNN模型]
    B --> C[提取常驻Runtime]
    C --> D[接入内存图像和31帧缓存]
    D --> E[发布带时间戳轨迹]
    E --> F[V0双频控制]
    F --> G[Supervisor安全仲裁]
    G --> H[低速实机]
    H --> I[Windows GUI]
    I --> J[ASR语音指令]
    J --> K[补TF和odom闭环]
```

近期最小闭环：

```text
RTSP摄像头
  → 常驻RobotTrack Runtime
  → 带时间戳的8点局部轨迹
  → P1～P4速度估计
  → 20Hz Controller
  → Command Supervisor
  → /cmd_vel
  → jetson2motion
  → Lite3
```

GUI和ASR在接口设计阶段纳入总体架构，但不应阻塞常驻推理与安全运动闭环的首次部署。
