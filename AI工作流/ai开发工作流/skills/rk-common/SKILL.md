---
name: rk-common
description: "Use when: working on Rockchip embedded software, SoC, BSP, HAL, RT-Thread, Linux driver, firmware, boot, multicore, mailbox, RPMsg, DMA, cache, interrupt, and board bring-up tasks."
---

# RK Common Skill

**【rk-common】Self-identification: when this skill is active, prefix every direct response with `【rk-common】`.**

## Purpose

Provide common Rockchip embedded engineering context and checks shared by development workflow agents.

## General Principles

1. Prefer existing BSP, HAL, RTOS, driver, and local module patterns.
2. Keep changes scoped to the requested feature or fix.
3. Treat logs, register dumps, map files, boot logs, and board commands as first-class evidence.
4. Separate conclusion, evidence, and assumptions.
5. Use ASCII diagrams for multi-core, interrupt, DMA, state machine, or data-flow explanations.
6. **Code-documentation sync**: any code change that modifies APIs, macros, configuration, or behavior must be accompanied by corresponding documentation updates in the same change set.

## Embedded Risk Checklist

- Interrupt context must not call blocking APIs.
- Shared memory, DMA, and multicore paths must define cache ownership rules.
- **Macro/function semantic role mismatch risk**: macros and functions with role-encoded parameter names (e.g., `SET_LINK_ID(_M, _R)` where `_M`=master, `_R`=remote) are a recurring source of bugs when the caller's contextual role differs from the callee's expected role. When reviewing or writing calls to such APIs, explicitly verify: (a) which variable maps to which semantic role; (b) whether the mapping holds in all caller contexts (both master-init and remote-init paths); (c) whether the callee-side code (e.g., `route_table`, `platform_interrupt_enable`) uses the decoded roles correctly for the caller's context.
- **Macro argument pure-value / operator precedence risk**: macros perform text substitution — when a compound expression (ternary, arithmetic, bitwise) is passed as an argument without outer parentheses, operators in the argument interact with operators in the macro body at C precedence levels, not the programmer's visual grouping. The classic silent failure: `MACRO(a?b:c)` where the macro body does `_X << N` — `<<` has higher precedence than `?:`, so the expression evaluates as `a ? b : (c << N)` instead of `(a?b:c) << N`. **Defense**: (a) macros MUST parenthesize every parameter use: `#define MACRO(x) ((x) << N)` not `(x << N)`; (b) callers MUST pass only simple values or parenthesized expressions to macros.
- **Shared resource initialization audit**: every shared resource (rpmsg-lite instance, mailbox channel, DMA stream, shared memory region, RPMsg endpoint) must have a clearly identified owner responsible for its init/deinit. In multi-core designs, verify that every core pair's communication channel has a paired init call (master_init ↔ remote_init). Open platform-level init files to build a coverage matrix — any empty cell is a design gap.
- Initcall and boot paths must use bounded waits.
- Clock/reset/pinctrl/resource configuration must match hardware ownership.
- Error paths must release resources and log actionable context.
- Public APIs must document ownership and lifetime.
- **Build scope expansion risk**: when build configuration changes (Kconfig, SConscript, Makefile, CMakeLists.txt) cause previously-excluded modules to enter the build, a full project build is mandatory to verify all newly-compiled units. Dormant bugs in these units (type errors, unreferenced functions, return-type mismatches) only surface under full compilation with `-Werror`.
- **Mechanical fix trap**: fixing compilation errors from a build scope change by mechanically satisfying the compiler (e.g., adding `INIT_*_EXPORT` to silence an "unused function" warning, changing a return type to match) can introduce runtime failures if the fix transforms a dormant syntax issue into an active code path. Every such fix must be accompanied by: (a) end-to-end call chain tracing; (b) implicit dependency precondition verification; (c) comparison with working reference code in the same module.
- **Auto-init ordering dependency**: when an `INIT_*_EXPORT` (or equivalent auto-init/constructor) function depends on a framework or subsystem that itself requires explicit initialization, do NOT rely on link-order to ensure the dependency runs first. Either (a) call init functions from the highest-priority init level, (b) explicitly call the dependency at the start of each auto-init function, or (c) add defensive guards (initialized flags) to handle the uninitialized case gracefully.
