---
name: generate-test-report
description: "Generate a Rockchip embedded board test case and test report from requirement, design, code changes, logs, or command output."
agent: rk-test
tools: [read, search, execute, edit]
argument-hint: "Describe the feature, test environment, and observed results"
---

Generate a test case and test report for this embedded development task:

{{input}}

The report must include:

- Test environment
- Test items
- Test purpose
- Test steps
- Expected result
- Actual result
- Build result
- Board test result
- Regression result
- Remaining risks

Use a table for test cases and make the steps executable by another engineer.
