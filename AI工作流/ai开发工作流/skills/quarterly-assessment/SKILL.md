---
name: quarterly-assessment
description: "Use when: writing quarterly assessment, quarterly performance review, quarterly work summary, work report analysis, Excel weekly report parsing, planned task analysis, unplanned task analysis, task scoring, and markdown assessment output."
argument-hint: "Quarter, Excel file path, optional markdown workspace path"
---

# Quarterly Assessment Skill

**【quarterly-assessment】Self-identification: when this skill is active, prefix every direct response with `【quarterly-assessment】`.**

## Purpose

Generate a quarterly assessment markdown document from a specified Excel file, weekly reports, and work-process documents. The skill helps analyze planned tasks, unplanned inserted tasks, task completion, work proportion, task score, and the best-performing task in the quarter.

Default work-process document root:

```text
/home/wujing/work/markdown/
```

## Inputs

The user should provide:

- Target quarter, for example `2026 Q1`, `2026Q2`, `2026 年第二季度`.
- Excel file path that contains weekly report or work record data.
- Optional markdown document root. If omitted, use `/home/wujing/work/markdown/`.
- Optional output markdown path. If omitted, propose a filename such as `quarterly_assessment_2026_Q2.md`.

If any required input is missing, ask for it before generating the final assessment.

## Data Sources

Use these sources in priority order:

1. Excel weekly report or work record file specified by the user.
2. Markdown work-process documents created or modified within the target quarter under `/home/wujing/work/markdown/`.
3. Existing task records, logs, issue notes, design docs, test reports, and review notes referenced by the Excel or weekly reports.

## Procedure

### 1. Parse Quarter Range

Convert the target quarter into a date range:

```text
Q1: Jan 01 - Mar 31
Q2: Apr 01 - Jun 30
Q3: Jul 01 - Sep 30
Q4: Oct 01 - Dec 31
```

Record the parsed date range in the output.

### 2. Parse Excel Work Records

Read the specified Excel file using an available structured parser or spreadsheet tool. Avoid ad hoc plain-text parsing when a spreadsheet parser is available.

Extract records within the target quarter. Normalize fields into this structure:

```text
date:
week:
task_name:
task_type: planned | unplanned | unknown
module:
description:
progress:
completion_status:
evidence:
risk_or_blocker:
output_docs:
```

If the Excel file does not explicitly mark planned and unplanned tasks, infer classification from wording and context, then mark assumptions clearly.

### 3. Scan Markdown Work Documents

Search under `/home/wujing/work/markdown/` for documents created or modified within the target quarter.

For each relevant document, assess quality using these dimensions:

- Completeness: whether background, process, conclusion, evidence, and next actions are present.
- Traceability: whether task, issue, commit, log, test, or customer context can be traced.
- Technical depth: whether root cause, design reasoning, alternatives, risks, or verification are explained.
- Readability: whether conclusion-first structure, diagrams, tables, and terminology explanations are used.
- Reusability: whether the document can guide future development, debugging, review, or customer response.

Score document quality from 0 to 100:

```text
90-100: excellent, reusable, evidence-rich, clear conclusion and complete process
75-89:  good, mostly complete, minor missing details
60-74:  acceptable, records key facts but limited analysis or evidence
40-59:  weak, fragmented or difficult to reuse
0-39:   poor, lacks conclusion, evidence, and usable structure
```

### 4. Aggregate Tasks

Group weekly records by task. For each task, summarize:

- Task name
- Planned or unplanned classification
- Related module or customer
- Work content
- Completion status
- Evidence and deliverables
- Related markdown documents
- Risks or blockers
- Work proportion
- Task score

### 5. Calculate Work Proportion

Estimate task proportion using available evidence in this order:

1. Explicit work hours or workload ratio from Excel.
2. Number of weekly report entries and task duration.
3. Number and quality of related deliverables.
4. Engineering judgment based on complexity and impact.

The total planned and unplanned proportions should add up to approximately 100%. If the source data is incomplete, state the estimation method.

### 6. Score Tasks

Score each task from 0 to 100 using these dimensions:

- Completion: whether the task reached expected outcome.
- Difficulty: technical depth, uncertainty, cross-module impact.
- Impact: customer value, product value, risk reduction, reuse value.
- Quality: code quality, test quality, document quality, maintainability.
- Timeliness: whether progress matched plan and blockers were handled.

Suggested scoring guide:

```text
90-100: outstanding result, high impact, high quality, reusable output
75-89:  completed well with clear evidence and good quality
60-74:  completed basic target with acceptable quality
40-59:  partially completed or weak evidence
0-39:   little progress or unclear value
```

### 7. Select Best Task

Select one best-performing task from the quarter. Consider:

- Progress and delivery certainty
- Technical difficulty
- Code quality
- Test quality
- Document output quality
- Customer or product impact
- Reuse value for future work

Explain why this task is the best with concrete evidence.

## Output Markdown Template

```markdown
# Quarterly Assessment: <year> <quarter>

## Conclusion

## Data Sources

- Excel: <path>
- Markdown root: /home/wujing/work/markdown/
- Quarter range: <start> to <end>

## Overall Summary

## Planned Tasks

| Task | Completion | Work Proportion | Score | Evidence |
|------|------------|-----------------|-------|----------|

### Planned Task Analysis

## Unplanned Inserted Tasks

| Task | Completion | Work Proportion | Score | Evidence |
|------|------------|-----------------|-------|----------|

### Unplanned Task Analysis

## Work Proportion Summary

| Category | Proportion | Notes |
|----------|------------|-------|
| Planned tasks |  |  |
| Unplanned tasks |  |  |

## Task Score Summary

| Task | Type | Score | Reason |
|------|------|-------|--------|

## Best Task Of The Quarter

### Selected Task

### Why It Is Best

### Evidence

## Document Quality Analysis

| Document | Related Task | Quality Score | Strengths | Problems |
|----------|--------------|---------------|-----------|----------|

## Risks And Improvements

## Next Quarter Suggestions
```

## Quality Requirements

- Use conclusion first, evidence second.
- Do not invent task completion or scores without evidence.
- Mark assumptions explicitly.
- Keep planned and unplanned tasks separated.
- Include both work proportion and task score for each task.
- Use tables for task lists and score summaries.
- Use concrete evidence from Excel and markdown documents.
