---
name: start-feature-workflow
description: "Start a Rockchip embedded feature development workflow with requirement analysis, solution research, software design, coding plan, test plan, code review checklist, and commit preparation."
agent: rk-dev-orchestrator
tools: [read, search, edit, execute, todo, agent]
argument-hint: "Describe the feature requirement or issue"
---

Start the Rockchip embedded development workflow for this task:

{{input}}

Follow these stages unless the user explicitly narrows the scope:

1. Requirement analysis
2. Solution research
3. Software design
4. Coding plan or implementation
5. Test case and test report
6. Code review checklist
7. Commit material

Expected deliverables:

- `01_requirement.md`
- `02_solution.md`
- `03_software_design.md`
- `04_implementation_notes.md`
- `05_test_case.md`
- `06_test_report.md`
- `07_code_review.md`
- `08_commit_message.md`

If required information is missing, list it before implementation.
