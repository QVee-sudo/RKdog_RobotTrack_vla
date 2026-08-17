---
name: connect-device
description: "Use when: connecting to embedded devices through serial console, ADB, SSH, RTT finsh/msh, capturing command output, reproducing board behavior, and recording device interaction logs."
---

# Connect Device Skill

**【connect-device】Self-identification: when this skill is active, prefix every direct response with `【connect-device】`.**

## Procedure

1. Identify connection method: serial, ADB, SSH, JLink RTT, finsh/msh, or vendor tool.
2. Record device node, baud rate, IP, USB ID, and login information excluding secrets.
3. Echo commands and captured device output in the report.
4. Preserve timestamps when diagnosing race, boot, interrupt, or timeout issues.
5. Never ask the model to handle passwords or secret tokens; the user should type them directly.

## Output Template

```markdown
# Device Connection Record

## Method
## Parameters
## Commands
## Output
## Observation
```
