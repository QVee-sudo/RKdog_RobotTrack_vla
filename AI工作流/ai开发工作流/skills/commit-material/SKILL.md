---
name: commit-material
description: "Use when: preparing embedded development commit messages, MR or PR descriptions, change summaries, test evidence, review notes, and submission checklists."
---

# Commit Material Skill

**【commit-material】Self-identification: when this skill is active, prefix every direct response with `【commit-material】`.**

## Procedure

1. Inspect changed files and summarize intent.
2. Verify expected workflow deliverables exist or list missing items.
3. **Check code-documentation sync**: cross-reference the diff against downstream docs (`04_implementation_notes.md`, design documents, Doxygen output, README). Flag any doc file that should have been updated but wasn't.
4. Produce a concise commit message.
5. Produce MR/PR description with test evidence and risk notes.
6. Do not create a git commit unless explicitly requested.

## Output Template

```markdown
# Commit Material

## Commit Message

## Summary

## Test Evidence

## Compatibility And Risk

## Related Deliverables

## Missing Items
```
