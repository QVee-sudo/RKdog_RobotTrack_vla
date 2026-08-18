# task-implement-lite3-simulation-0818 - PROBLEM

## Active

| ID | Problem | Root cause | Fix | Status |
|----|---------|------------|-----|--------|

## Resolved

| ID | Problem | Root cause | Fix | Resolved |
|----|---------|------------|-----|----------|
| SIM-001 | 首轮 pytest 无法导入 `robottrack_sim` | 从仓库根运行时包目录不在 `sys.path` | 测试显式加入 ROS 包根路径 | 2026-08-18 |
| SIM-002 | 便携性测试误匹配自身的 Windows 路径字符串 | 检查样例本身包含被禁止的字面量 | 改用不自匹配的驱动器路径正则 | 2026-08-18 |
