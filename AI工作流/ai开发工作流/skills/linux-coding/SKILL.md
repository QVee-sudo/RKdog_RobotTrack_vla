---
name: linux-coding
description: "Use when: coding Linux kernel, driver, device tree, userspace helper, sysfs, debugfs, ioctl, workqueue, interrupt, DMA, power management, and embedded Linux changes."
---

# Linux Coding Skill

**【linux-coding】Self-identification: when this skill is active, prefix every direct response with `【linux-coding】`.**

## Procedure

1. **Read every header first** (mandatory): before implementing any `.c` file, read all `.h` headers it includes. Cross-verify types, signatures, struct members, macros, error codes, and kernel API existence against actual header declarations.
2. Follow existing kernel or userspace style in the target tree.
2. Validate device tree bindings, clocks, resets, regulators, pinctrl, IRQ, and DMA resources.
3. Use correct context rules for IRQ, threaded IRQ, workqueue, tasklet, and process context.
4. Handle probe/remove and error path resource cleanup.
5. Prefer kernel-managed resource helpers when available.
6. Add debugfs/sysfs/ioctl only with clear ABI and permission considerations.
7. Define build and runtime validation commands.
8. **Design-vs-implementation consistency check** (mandatory):
   - Compare the actual implementation against requirement, solution, and software design documents.
   - Identify every deviation: API signatures, data structures, constants, state machines, error codes, directory layout, behavior semantics, and naming.
   - Output all discrepancies to `09_design_vs_impl_diff.md` in the same directory as the design documents. Format: table per category with columns: Item, Design Doc (section ref), Actual Code (file:line), Impact, Recommendation.
   - Mark each deviation as **ACCEPTED**, **PENDING_UPDATE**, or **FIX_REQUIRED**.

## Checklist

- **Header-first discipline** (mandatory, before writing any `.c`): read all included `.h` files via `glob` + `view`; cross-verify every type name, function signature, struct member name, macro name, error code enum value, and kernel API existence against the actual header. Never rely on design docs or memory alone.
- **Macro/function parameter semantic matching**: when calling a macro or function whose parameter names encode semantic roles (e.g., `init(owner, target)`, `map(master, slave)`), the caller MUST map variables to parameters by **semantic role**, not by positional convenience or type compatibility alone. The highest risk is asymmetrical contexts where the caller plays a different role than the callee expects — explicitly verify the mapping is correct for every call path.
- **Macro argument pure-value principle**: when passing a compound expression as a macro argument, the expression MUST be parenthesized `MACRO((expr))` or pre-computed into a temporary variable. Text-substitution macros cause the argument's operators to interact with the body's operators at C precedence — `MACRO(a?b:c)` with body `_X << N` silently miscompiles because `<<` binds tighter than `?:`. Use temporary variables or explicit outer parentheses.
- Probe defers correctly when resources are unavailable.
- Remove path cleans up all resources.
- PM suspend/resume is considered when relevant.
- Locking protects shared state.
- User ABI changes are documented.
- **No magic numbers**: enumerated values must use named constants from public headers, not raw integers.
- **Handler registration completeness**: every handler/callback function must have a corresponding registration call (e.g., `register_*()`, `request_irq()`, `class_create()`). A handler defined but never registered is a bug — grep for each handler name to verify it appears in a registration site.
- **Macro grouping**: code controlled by the same `#ifdef`/`#if` must be grouped into one contiguous block per macro within a file. Role-separated or feature-gated code must not be scattered across multiple `#ifdef` blocks.
- **Code-documentation sync**: all doc files referencing changed APIs, macros, or behavior must be updated alongside code changes.
