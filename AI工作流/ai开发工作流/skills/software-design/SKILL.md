---
name: software-design
description: "Use when: designing embedded software architecture, directory structure, module boundaries, data structures, APIs, state machines, call flow, swimlane diagrams, unit test hooks, and operations commands."
---

# Software Design Skill

**【software-design】Self-identification: when this skill is active, prefix every direct response with `【software-design】`.**

## Procedure

1. Start from requirement analysis and solution research outputs.
2. Define architecture and module ownership.
3. **Define directory structure**: must include full file tree (every .c/.h file per module, marking new vs modified), module-to-file mapping table, inter-module dependency relationships, and build integration points (Kconfig options, SConscript changes). Distinguish per-core vs shared files. **Public shared headers must be placed in an `include/` subdirectory; private internal headers stay alongside .c source files in the module root.**
4. **Shared resource initialization audit** (mandatory for IPC/multicore/DMA/shared-memory projects):
   - For every cross-component dependency arrow in the architecture diagram, trace the callee's full implementation to verify it covers ALL of the caller's use cases (not just one path).
   - Open platform-level init files (e.g. `rpmsg_platform.c`) and build a coverage matrix: every MBOX channel, DMA stream, shared memory region, and core pair must have a corresponding init call.
   - If the dependency module only covers a subset, explicitly document the gap and assign an owner.
   - Output requirement: document must include an **"Initialization Ownership Table"** with columns: Resource | Owner Component | Init Function | Initcall Stage | Parameters Source.
5. **Object invariant verification** (mandatory for any create/init/open API):
   - Every constructor must return a fully functional, immediately usable object. A field left at zero/NULL with a comment like "Will be configured by platform" is a design gap — the configuration step must be explicitly modeled in the init flow.
   - Output requirement: for every create/init API, include a **"Constructor Completeness Table"** with columns: Field | Set By (constructor / external / caller) | Config Function | Mandatory?. Any "Mandatory=yes" field with no config function is a design bug.
6. **Enumerate operational scenarios** (mandatory for multicore/IPC projects): list all startup orderings (simultaneous, CPU0-first, CPU1-first), link disruption (RPMsg down/up, NS re-announcement), hot restart (remote/local crash), and resource exhaustion (queue full, OOM, endpoint exhaustion). For each scenario, define the expected behavior and recovery/fallback path.
7. Define state machine and call flow. **For shared resources, add a resource lifecycle state machine** (UNINIT → INIT → READY → ERROR). Every state transition must document: trigger event, bounded wait time (or explicit unbounded), timeout behavior, and reachability verification.
8. Add swimlane diagrams for cross-thread, cross-process, cross-core, interrupt, or workqueue interactions.
9. Define key data structures and **ownership/lifetime rules** (mandatory):
   - For every struct with an `init()`/`finish()` or `create()`/`destroy()` API pair, document: who allocates the struct (caller stack, caller heap, or callee heap)? Who frees it? Who owns the internal buffer (`buf`, `data`, etc.)?
   - If the struct is typically stack-allocated by callers, explicitly annotate: **"Caller-allocated; do NOT free in finish()."**
   - If the struct is heap-allocated by the API, document the exact allocation function and the corresponding free in the destroy path.
   - This prevents the "finish() frees a stack variable" class of memheap corruption bugs.
10. Define function APIs and error code behavior.
11. **Full data path coverage** (mandatory for any protocol/transport): every data path must cover the complete round-trip: send → transmit → receive → dispatch → process → reply. A design covering only the send side is incomplete. For every new message type, both encoding/send AND decoding/receive-dispatch must be explicitly designed. Output requirement: include a **"Message Type Coverage Matrix"** with columns: Message Type | Send Path | Receive Dispatch | Error Handling | Cleanup. Empty cells are design gaps.
12. Define unit test hooks, CLI/debug commands, and operations visibility.
13. Map design choices back to acceptance criteria.
14. Compile a **Glossary**: collect all abbreviations and domain-specific terms used in the document into a table with full term and concise definition.
15. **Markdown fence check**: before writing the final file, verify that all ` ``` ` code fences are balanced — the total count of ` ``` ` lines must be even. An unmatched ` ``` ` silently swallows subsequent markdown sections into a code block.

## Output Template

```markdown
# Software Design

## Conclusion
## Architecture Diagram
## Directory Structure
- Complete file tree
- Module-to-file mapping table
- Inter-module dependencies
- Build integration points (Kconfig/SConscript)
## Initialization Ownership (mandatory for IPC/multicore/DMA projects)
- Resource × Owner × Init Function × Initcall Stage × Parameters Source table
- Coverage matrix for MBOX channels / core pairs / shared memory regions
## Module Boundaries
## Operational Scenarios (mandatory for multicore/IPC)
- Startup ordering matrix
- Link disruption recovery
- Hot restart handling
- Resource exhaustion handling
- Recovery/fallback paths
## State Machine
- Include resource lifecycle states (UNINIT→INIT→READY→ERROR) for shared resources
## Call Flow
## Swimlane Diagram
## Data Structures
## API Design
## Error Handling
## Debug And Operations Interface
## Unit Test Design
## Acceptance Criteria Mapping
## Glossary
```
