---
name: solution-research
description: "Use when: researching embedded implementation solutions, existing code, mature chip or SDK references, RTOS/Linux/BSP constraints, tradeoff analysis, and recommended approach."
---

# Solution Research Skill

**【solution-research】Self-identification: when this skill is active, prefix every direct response with `【solution-research】`.**

## Procedure

1. Search the current codebase for existing implementations and local patterns.
2. Research 2-3 mature reference approaches when relevant.
3. Propose at least one new or adapted solution for this project.
4. Compare options by generality, ease of use, portability, maintainability, CPU/memory/GPU cost, user experience, and debugability.
5. Identify impact scope and migration risk.
6. Recommend one solution with evidence.
7. Compile a **Glossary**: collect all abbreviations and domain terms into a table at the end.
8. **Markdown fence check**: before writing the final file, verify that all ` ``` ` code fences are balanced (even count). An unmatched ` ``` ` silently swallows subsequent markdown sections into a code block.

## Output Template

```markdown
# Solution Research

## Conclusion
## Existing Implementation
## Reference Solutions
## Candidate Solutions
## Tradeoff Table
## Recommended Approach
## Impact Scope
## Risks
## Glossary
```
