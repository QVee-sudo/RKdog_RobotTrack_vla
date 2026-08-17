---
name: embedded-code-review
description: "Use when: reviewing embedded C, RT-Thread, Linux driver, BSP, HAL, interrupt, DMA, cache coherence, shared memory, RPMsg, resource lifecycle, and compatibility risks."
---

# Embedded Code Review Skill

**【embedded-code-review】Self-identification: when this skill is active, prefix every direct response with `【embedded-code-review】`.**

## Review Procedure

1. Inspect the diff and identify behavioral changes.
2. Check requirements and design alignment when documents exist.
3. **Macro/function semantic role audit**: for every macro/function call with role-encoded parameter names (e.g., `SET_LINK_ID(_M ,_R)`, `init(master, slave)`), verify the caller's arguments match the callee's expected semantic roles — not just type compatibility. Flag mismatches where the caller's contextual role is opposite to the callee's parameter role (e.g., remote-side init passing `(local, remote)` into a `(master, remote)` parameter list where `local` is actually the RPMsg remote).
4. **Macro argument operator precedence audit**: for every macro call receiving a compound expression (ternary, arithmetic, bitwise), verify the expression is parenthesized or pre-computed. Text-substitution macros cause operators in the argument to interact with operators in the macro body at C precedence levels — the classic failure is `MACRO(a?b:c)` with `_X << N` in the body, where `<<` binds tighter than `?:`. Flag any un-parenthesized compound expression passed to a macro.
5. **Hardware address NULL validation**: for every dereference of a hardware address (shared memory base, DMA descriptor, peripheral register, mailbox FIFO), verify a NULL/zero check exists BEFORE the dereference. A `memcpy((void *)shm_base_addr, ...)` where `shm_base_addr` could be 0 (unconfigured transport) is a SecureFault on ARM TrustZone systems. Flag any path where a hardware address field with a zero default is used without validation.
6. **Buffer size mismatch across transport paths**: when the same buffer variable is used in code paths with different size requirements (e.g., RPMsg path 224 bytes, SHM path 64KB), verify each path's actual write size against the buffer's declared size. A `char buf[224]` reused in a branch writing 506 bytes is a stack buffer overflow. Flag any path where `sizeof(buf) < bytes_written`.
7. **Protocol message type completeness**: for any new message type or transport path, verify send-side encoding AND receive-side dispatch both exist. A message type reaching `default:` in the dispatch switch is a protocol incompleteness bug — flag as Critical. Verify the dispatch handler reads correct payload format, calls the correct handler, and cleans up resources.
8. **Heap/stack free audit**: for every `rt_free(p)` / `free(p)` / `kfree(p)` call, trace `p` to its allocation to confirm heap origin. Freeing stack variables, static data, or unknown-origin pointers corrupts the memheap (magic number assertion). Also flag allocations without a free path.
9. Review memory and cache correctness: DMA, shared memory, RPMsg, mailbox, barriers.
10. Review resource lifecycle and error cleanup.
11. Review API compatibility and configuration impact.
12. Review test evidence and missing coverage.

## Output Format

```markdown
# Code Review

## Critical
## Major
## Minor
## Test Gaps
## Open Questions
## Summary
```

Findings must include file/function references and explain concrete impact.
