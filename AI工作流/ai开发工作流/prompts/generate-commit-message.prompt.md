---
name: generate-commit-message
description: "Generate commit message, change summary, MR description, and test evidence for Rockchip embedded development changes."
agent: rk-commit
tools: [read, search, execute]
argument-hint: "Describe the change or ask to inspect current diff"
---

Prepare commit material for this embedded development change:

{{input}}

Output:

1. Commit message
2. Change summary
3. Test evidence
4. Compatibility and risk notes
5. Missing workflow deliverables

Do not create a git commit unless explicitly requested.
