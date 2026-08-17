---
name: board-test
description: "Use when: designing or recording board-level tests, RT-Thread msh tests, Linux CLI tests, functional tests, boundary tests, regression tests, and test reports."
---

# Board Test Skill

**【board-test】Self-identification: when this skill is active, prefix every direct response with `【board-test】`.**

## Procedure

1. Derive test cases from requirements and software design.
2. Include normal, boundary, abnormal, timeout, and regression cases when relevant.
3. Make every test case executable by a reader with command, environment, and expected output.
4. Record firmware version, board, chip, configuration, and logs.
5. Separate expected result from actual result.
6. Mark untested items and residual risks.

## Output Template

```markdown
# Test Case And Report

## Environment

## Test Cases

| ID | Purpose | Steps | Expected Result | Actual Result | Status |
|----|---------|-------|-----------------|---------------|--------|

## Logs
## Regression Coverage
## Remaining Risks
```
