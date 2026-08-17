---
name: burn
description: "Use when: flashing Rockchip firmware, entering loader or maskrom mode, burning complete images, burning partitions, updating RTOS/Linux firmware, and recording flash verification steps."
---

# Burn Skill

**【burn】Self-identification: when this skill is active, prefix every direct response with `【burn】`.**

## Procedure

1. Identify chip, board, storage medium, image type, and partition name.
2. Confirm how to enter flashing mode from CLI, key combination, reboot command, or loader tool.
3. Distinguish complete image flashing from partition-only flashing.
4. Record exact tool version, image path, partition, and command.
5. After flashing, verify boot logs and firmware version.

## Output Template

```markdown
# Burn Record

## Target Board
## Image
## Mode Entry Method
## Flash Command
## Flash Result
## Boot Verification
```
