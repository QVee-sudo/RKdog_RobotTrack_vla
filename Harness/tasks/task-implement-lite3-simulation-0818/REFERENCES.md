# task-implement-lite3-simulation-0818 - REFERENCES

## Logs

| Description | File / Command | Date |
|-------------|---------------|------|
| 仿真包静态测试 | `python -m pytest rkros_ws/src/robottrack_sim/test -q` | 2026-08-18 |
| Python 语法检查 | `python -m py_compile`（包内全部 `.py`） | 2026-08-18 |
| XML 静态解析 | `xml.etree.ElementTree` 解析 package/Xacro/world | 2026-08-18 |

## Evidence

| What | Pointer | Verified |
|------|---------|----------|
| 仿真包实现 | `rkros_ws/src/robottrack_sim` | yes |
| Linux 分阶段手册 | `docs/Lite3视觉VLA仿真环境搭建.md` | yes |
| 上游提交锁 | `rkros_ws/src/robottrack_sim/third_party.repos` | yes |

## Links

| Description | URL / Path |
|-------------|------------|
| rl_sar v3.2.0 | https://github.com/fan-ziqi/rl_sar/releases/tag/v3.2.0 |
| Gazebo ROS P3D API | https://docs.ros.org/en/rolling/p/gazebo_plugins/generated/classgazebo__plugins_1_1GazeboRosP3D.html |

## Notes

- Windows 维护机没有安装或运行 ROS/Gazebo；动态证据必须由 Linux 开发机补充。
