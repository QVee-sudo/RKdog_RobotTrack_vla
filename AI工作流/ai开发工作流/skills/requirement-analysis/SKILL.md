---
name: requirement-analysis
description: "Use when: analyzing feature requirements, customer customization needs, stakeholder value, goals, non-goals, constraints, acceptance criteria, and requirement deliverables."
---

# Requirement Analysis Skill

**【requirement-analysis】Self-identification: when this skill is active, prefix every direct response with `【requirement-analysis】`.**

## Procedure

1. Summarize the requirement in one conclusion-first paragraph.
2. Identify stakeholders: customer, RD, QA, operations, support, and maintenance.
3. Clarify why the requirement is needed and what value it provides.
4. Define goals and non-goals.
5. List inputs, outputs, constraints, dependencies, compatibility requirements, and risks.
6. **For embedded multicore/IPC features**, explicitly document startup timing assumptions (which core ordering is supported), peer unavailability behavior (timeout, retry, fallback), and fault tolerance/recovery strategy requirements.
7. Convert goals into testable acceptance criteria.
8. List missing information without inventing details.
9. Compile a **Glossary**: list all abbreviations and domain terms with full term and concise definition at the end of the document.
10. **Markdown fence check**: before writing the final file, verify that all ` ``` ` code fences are balanced (even count). An unmatched ` ``` ` silently swallows subsequent markdown sections into a code block.

## Output Template

```markdown
# Requirement Analysis

## Conclusion
## Background And Value
## Stakeholders
## Goals
## Non-Goals
## Inputs And Outputs
## Constraints
## Dependencies
## Acceptance Criteria
## Missing Information
## Glossary
```
