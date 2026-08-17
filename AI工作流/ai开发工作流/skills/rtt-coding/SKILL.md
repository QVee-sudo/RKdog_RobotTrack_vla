---
name: rtt-coding
description: "Use when: coding RT-Thread or RTOS features, drivers, BSP code, finsh/msh commands, timers, threads, semaphores, events, interrupts, cache, and embedded C implementation."
---

# RT-Thread Coding Skill

**【rtt-coding】Self-identification: when this skill is active, prefix every direct response with `【rtt-coding】`.**

## Procedure

1. **Read every header first** (mandatory): before implementing any `.c` file, use `glob` + `view` to read all `.h` headers it includes. Cross-verify types, signatures, struct members, macros, and error codes against the actual header declarations — never rely on memory.
2. Verify the implementation matches software design, requirement analysis, and solution research.
2. Follow local RT-Thread style and naming patterns.
3. Use appropriate RT-Thread primitives: thread, timer, semaphore, mutex, event, mailbox, workqueue, or device framework.
4. Avoid blocking operations in interrupt context.
5. Add parameter checks, timeout handling, and clear error returns.
6. Handle cache consistency for DMA, RPMsg, mailbox, and shared memory.
7. Add finsh/msh CLI or test hook when required for acceptance.
8. **Design-vs-implementation consistency check** (mandatory):
   - Compare the actual implementation against `01_requirement.md`, `02_solution.md`, and `03_software_design.md`.
   - Identify every deviation: API signatures, data structures, constants, state machines, error codes, directory layout, behavior semantics, and naming.
   - Output all discrepancies to `09_design_vs_impl_diff.md` in the same directory as the design documents. Format: table per category with columns: Item, Design Doc (section ref), Actual Code (file:line), Impact, Recommendation.
   - Mark each deviation as **ACCEPTED**, **PENDING_UPDATE**, or **FIX_REQUIRED**.
9. **Post-coding deliverables**:
   - Generate Doxygen docs: create a Doxyfile in the source directory with `EXTRACT_ALL=YES`, `EXTRACT_STATIC=YES`, `RECURSIVE=YES`, `OUTPUT_DIRECTORY = doc`, input = `include/` and current directory; run `doxygen` and verify zero errors.
   - Write `04_implementation_notes.md` to the software-design peer directory, covering: compile macros (purpose + suggested values), test demo usage, and CLI commands with examples.

## Checklist

- **Header-first discipline** (mandatory, before writing any `.c`): read all included `.h` files via `glob` + `view`; cross-verify every type name, function signature, struct member name, macro name, error code enum value, and RTOS API existence against the actual header. Never rely on design docs or memory alone.
- **Object invariant on construction**: after calling any create/init/open, verify the object is immediately usable — all essential fields must be set to valid non-zero values. A field left at zero/NULL with `/* Will be configured by platform */` is a constructor invariant violation. Before writing a constructor, grep for all consumers of the object's fields and verify each consumer can tolerate the post-constructor default value.
- **Fail fast on invalid operational state**: before dereferencing any hardware address (shared memory base, DMA descriptor, peripheral register, mailbox FIFO), validate it is non-NULL. Add `RT_ASSERT(base_addr != 0)` at function entry. For transport-layer functions, verify the transport is READY before accessing hardware — a transport in UNINIT state must fail immediately with an error code, not dereference NULL.
- **TODO/FIXME/HACK enforcement**: any TODO comment describing a missing functional requirement MUST be paired with a compile-time `#error` or runtime `RT_ASSERT(0)` — a passive comment like `/* Will be configured by platform */` with no enforcement is TODO-driven development and will survive review/testing until field failure. If the TODO is a deliberate deferral, replace it with a tracking issue/task ID reference.
- **Variable-size data buffer sizing**: when a function has multiple transport paths with different size limits (e.g., RPMsg 224B vs SHM 64KB), the large-path buffer must be sized for the large path, not the small one. Using `char buf[RPC_RPMSG_MAX_PAYLOAD]` in an SHM branch is a stack buffer overflow. Prefer heap allocation (`rt_malloc(actual_size)`) for large-data paths — embedded thread stacks are typically 4-16KB. Verify data is consumed synchronously before freeing.
- **Protocol message type coverage**: when adding a new message type, you must handle it in ALL dispatch/receive paths. A message type that has a send-side encoder but no receive-side case in the dispatch switch is a protocol incompleteness bug. Before completing: (a) grep for the dispatch switch statement, (b) confirm the new type has a case, (c) trace the case to verify correct payload reading, handler calling, and resource cleanup.
- **Macro/function parameter semantic matching**: when calling a macro or function whose parameter names encode semantic roles (e.g., `SET_LINK_ID(_M, _R)` where `_M`=master, `_R`=remote), map caller variables to callee roles by **semantics**, not by position. When the caller plays a different role than the callee parameter expects, explicitly compute the correct mapping. Trace every such call to verify correctness — asymmetrical contexts (e.g., remote-side code calling a master-parameterized API) are the highest risk.
- **Macro argument pure-value principle**: when passing a compound expression (ternary, arithmetic, function call, bitwise) as an argument to a **macro**, the expression MUST be parenthesized or pre-computed into a temporary variable. Macros use text substitution — operators in the argument interact with operators in the macro body at C precedence levels, not visual grouping. Classic bug: `MACRO(a ? b : c)` where body has `_X << N` — `<<` binds tighter than `?:`, producing silent wrong results. Fix: `uint8_t v = a ? b : c; MACRO(v);`
- Input validation is present.
- **Heap/stack memory ownership**: every `rt_free(p)` must free heap-allocated memory only (traceable to `rt_malloc`/`rt_calloc` in the same module). Stack variables, static/global data, and pointers of unknown origin MUST NOT be freed — this causes memheap magic-number assertion failure. Every heap allocation must have a documented free path. API `init()`/`finish()` pairs must document whether `finish()` frees the struct; if all callers stack-allocate, `finish()` must not free.
- Error paths release resources.
- Timer/thread/device lifecycle is paired.
- Blocking APIs are not used in ISR.
- Shared memory ownership and cache ops are explicit.
- Debug logs include enough context and avoid noise.
- **No magic numbers**: core IDs, message types, error codes, states, and enumerated values must use named constants from public headers, not raw integers.
- **Handler registration completeness**: every handler/callback function must have a corresponding registration call (e.g., `rpc_register_func()`, `rt_device_register()`, MSH command export). A handler defined but never registered is a bug — grep for each handler name to verify it appears in a registration site.
- **Macro grouping**: code controlled by the same `#ifdef`/`#if` must be grouped into one contiguous block per macro within a file. Server/client or role-separated code must not be interleaved — keep all code for each role under a single `#ifdef` block.
- **Code-documentation sync**: all doc files referencing changed APIs, macros, or behavior must be updated alongside code changes — especially `04_implementation_notes.md`, Doxygen output, and design documents.
- **Build scope change verification**: when build configuration changes (Kconfig, SConscript, Makefile, CMakeLists.txt, etc.) cause previously-uncompiled code to enter the build, a full project build must be run to catch dormant bugs in newly-exposed compilation units. Do not assume incremental or module-only build is sufficient.
- **Mechanical fix trap**: when fixing compilation errors or warnings triggered by a build scope change, mechanically satisfying the compiler is insufficient. For each fix point you must: (a) perform end-to-end code path tracing through the full call chain; (b) verify all implicit dependencies (initialization, resources, locks, semaphores) have their preconditions met at every call site; (c) compare against working code paths in the same file or module. When the fix involves adding an auto-init macro (`INIT_*_EXPORT`, `__attribute__((constructor))`, etc.), trace the complete call chain that will execute at system startup and confirm every precondition is satisfied.
- **Auto-init ordering dependency**: when an `INIT_*_EXPORT` (or equivalent auto-init/constructor) function depends on a framework or subsystem that itself requires explicit initialization, do NOT rely on link-order to ensure the dependency runs first. Either (a) call init functions from the highest-priority init level, (b) explicitly call the dependency at the start of each auto-init function, or (c) add defensive guards (initialized flags) to handle the uninitialized case gracefully.
- Doxygen documentation has been generated without errors.
- `04_implementation_notes.md` has been written with macros, demo usage, and CLI reference.
