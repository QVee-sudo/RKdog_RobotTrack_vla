---
name: compile
description: "Use when: installing or selecting embedded build environments, board defconfig, SDK build, separate module build, SCons, Make, CMake, RT-Thread, Linux kernel, BSP, and firmware compilation."
---

# Compile Skill

**【compile】Self-identification: when this skill is active, prefix every direct response with `【compile】`.**

## Procedure

1. Identify target SDK, board, chip, OS, and build system.
2. Locate build documentation, defconfig, environment scripts, and previous build commands.
3. Confirm toolchain availability before building.
4. Select board configuration or target image explicitly.
5. Prefer minimal module build when validating a small change confined to already-compiled source files.
6. **When build configuration files (Kconfig, SConscript, Makefile, CMakeLists.txt) are modified in ways that cause previously-uncompiled source files to enter the build**, a full project build is mandatory. Build config changes expand compilation scope; dormant bugs in newly-exposed units (type mismatches, unused functions, missing returns) only surface under full compilation.
7. **Mechanical fix trap — after fixing build-scope-change errors, don't assume correctness**: when the build errors from step 6 are fixed (return types changed, `INIT_*_EXPORT` macros added, unused-function warnings silenced), the fixes may have transformed previously-dead code into actively-executing code paths. For each fix, trace the end-to-end call chain that will now execute at runtime, verify all implicit dependency preconditions (init functions, locks, resources), and compare against working reference code in the same module. A clean build does not guarantee correct runtime behavior.
8. **Auto-init ordering risk during build verification**: when `INIT_*_EXPORT` (or equivalent auto-init/constructor) functions depend on a framework or subsystem that requires explicit initialization (e.g., `rpc_core_init()`), link-order determines execution order among same-priority init functions and is non-deterministic across build configurations. After any build configuration change, verify that dependent auto-init functions do not execute before their prerequisite init routines. Mitigations: (a) place init calls at the highest-priority init level, (b) explicitly call the dependency at the start of each auto-init function, or (c) add defensive guards (initialized flags).
9. Capture build command, output summary, and errors.

## Output Template

```markdown
# Compile Record

## Target
## Environment
## Configuration
## Command
## Result
## Errors Or Warnings
## Next Action
```
