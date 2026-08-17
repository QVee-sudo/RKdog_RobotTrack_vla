# RobotTrack Persistent Runtime Extraction Plan

## 1. Purpose

This is the implementation packet for turning the current file-oriented
MiniCPM-RobotTrack demo into a persistent in-memory engine suitable for the VLA ROS
runtime. It records current source evidence, the minimum lifecycle boundary, staged
changes and verification gates. The model-zoo checkout is a read-only source and
Golden reference; production code is imported into and owned by the VLA workspace.
This plan does not claim board results that have not been run.

Source worktree audited:

`D:\project\v1.0.5b10\rknn3-model-zoo`, branch
`feature/minicpm-robottrack`, HEAD `340d1126`.

The worktree already contains an unrelated modified `README.md` and untracked ZIP;
both remain untouched. Imported files retain their original copyright and
Apache-2.0 notices plus a provenance record containing source path and commit.

## 2. Current Source Evidence

| Fact | Evidence | Consequence |
|---|---|---|
| Public API is one JSONL/file batch call | `cpp/robot_track.h:34-59` | No in-memory frame or long-lived engine API |
| DINO, SigLIP, Adapter, Backbone and Head are five local `RknnModel` objects | `cpp/robot_track.cc:1092-1113` | Reused inside one batch call, destroyed when the call returns |
| `RknnModel` already owns reusable RKNN contexts and tensor memory with RAII cleanup | `cpp/robot_track.cc:470-703` | Move ownership into an engine; do not rewrite the RKNN wrapper |
| Tokenizer and static Policy assets load inside the batch call | `cpp/robot_track.cc:1127-1139` | They must become engine-lifetime members |
| Image preprocessing accepts paths, decodes files and resizes to 384x384 | `cpp/robot_track_preprocess.h:42-46`, `cpp/robot_track_preprocess.cc:257-307` | Runtime needs a separate exact-size RGB memory entry, not temporary files |
| The fixed contract is 31 history frames and an 8x3 trajectory | `cpp/robot_track.cc:46-63` | History and output sizes are compile-time invariants |
| Empty/short history is left-padded; overlong history keeps the newest 31 | `cpp/robot_track.cc:835-870` | Streaming history must reproduce the same order and padding |
| Instruction text is tokenized for every selected JSONL sample | `cpp/robot_track.cc:1213` | Cache tokens by immutable instruction version/text pair |
| Output shape is checked at 24 FP16 elements, then converted without a finite check | `cpp/robot_track.cc:1310-1319` | Engine must reject NaN/Inf before returning success |
| Golden mode only prints metrics and has no pass threshold | `cpp/robot_track.cc:987-1015`, `:1327-1336` | Capture repeatability first, then freeze an evidence-based threshold |
| No model assets, Golden `.npy` or installed demo binary exist in this local checkout | local filesystem audit on 2026-08-17 | Board/cross-runtime verification cannot be performed here yet |
| There is no dedicated automated C++ test target for this example | repository test/CMake search | Lifecycle and pure state tests must be added with the refactor |

## 3. Current Call Flow

```text
run_robot_track_sequence
  -> load JSONL and resolve image paths
  -> initialize five RKNN models
  -> load tokenizer and Policy assets
  -> decode/deduplicate all files and prepare RGB
  -> DINO + SigLIP for all unique images
  -> pack a 31-slot coarse window including current + current fine tokens
  -> tokenize instruction
  -> Adapter -> sequence assembly -> Backbone -> Head
  -> FP16 to 24 floats
  -> optional metric print
  -> save trajectory_NNN.npy
  -> return and destroy all five models/assets/tokenizer
```

This is efficient for one offline batch because it deduplicates image paths and
initializes models once per batch. It is not a streaming Runtime: calling it for
each camera frame reloads every model and static asset, redoes file I/O and loses
the previous visual state.

## 4. Target Boundary

Keep the existing `RknnModel`, tensor conversion, Policy sequence assembly and
offline CLI behavior. Add one small public PImpl boundary:

```cpp
struct RobotTrackEngineConfig {
  std::string model_dir;
  uint32_t dino_core_mask;
  uint32_t siglip_core_mask;
  uint32_t policy_core_mask;
};

struct RobotTrackRgbFrameView {
  const uint8_t* data;        // RGB888
  size_t size;                // exactly 384 * 384 * 3
  size_t width;               // exactly 384 in V0
  size_t height;              // exactly 384 in V0
  size_t stride;              // exactly 384 * 3 in V0
};

class RobotTrackEngine {
 public:
  explicit RobotTrackEngine(const RobotTrackEngineConfig& config);
  ~RobotTrackEngine();

  int set_instruction(uint64_t version, const std::string& text);
  int infer(const RobotTrackRgbFrameView& frame, RobotTrackResult* result);
  void reset_history();
  size_t history_size() const;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};
```

V0 deliberately requires exact 384x384 contiguous RGB. Resize and ROS encoding
conversion belong in the adapter/preprocess seam and can be tested separately;
the engine must not accept ambiguous BGR, padded or borrowed memory after the call
returns.

The engine is single-owner and not thread-safe. The ROS Runtime owns one inference
worker and a latest-frame queue of depth one. This avoids hidden locks around RKNN
contexts and makes cancellation/backpressure an adapter responsibility.

## 5. Engine-Owned State

`RobotTrackEngine::Impl` owns:

- Five `RknnModel` instances initialized once and destroyed once.
- One `RobotTrackTokenizer` and one immutable `PolicyAssets` value.
- The last accepted instruction version, text, token IDs and attention mask.
- A deque of at most 31 successfully committed coarse visual features.
- Reusable current-frame and Policy staging buffers where parity permits.
- Counters/timing needed to prove initialization count, inference count and cache
  hits; these are observability, not control state.

History semantics must reproduce `pack_selected_visual()`:

1. Run DINO and SigLIP exactly once for the current RGB frame.
2. Concatenate current coarse/fine features.
3. Build a transient 31-slot window by appending current coarse features to the
   committed history, retaining the newest 31 frames.
4. Left-pad that transient window with its oldest frame until all 31 slots are
   filled; on the first inference this repeats current coarse features 31 times.
5. Use current-frame fine features alongside the current-inclusive coarse window.
6. After a successful trajectory is produced, append current coarse features to the
   committed history and
   evict the oldest entry if the deque exceeds 31.
7. Failed inference does not advance history.

Instruction semantics:

- A new higher version tokenizes once and atomically replaces the cached snapshot.
- The same version with identical text is a no-op/cache hit.
- The same version with different text or a lower version is rejected.
- History is preserved across ordinary instruction updates; only explicit
  `reset_history()` or engine recreation clears visual state.

## 6. Failure Contract

Initialization fails without exposing a partially usable engine. `infer()` returns
failure and leaves history unchanged when any of these occur:

- Frame pointer, size, dimensions or stride violates the exact RGB contract.
- Instruction has not been set or tokenization failed.
- An RKNN call or tensor type/shape check fails.
- The Head output is not exactly 24 values.
- Any converted trajectory value is NaN or Inf.

The engine never returns a previous trajectory as if it were current. The ROS
adapter publishes fault/status and stops publishing valid trajectories; controller
and supervisor watchdogs then stop motion.

## 7. Staged Implementation

### Stage A - Freeze offline baseline

1. On the target RKNN platform, save the current binary/version, model hashes,
   input JSONL/image hashes, trajectory output and repeated-run metrics.
2. Run the same sample at least 10 times to measure natural RKNN variance.
3. Freeze the Golden pass threshold from measured variance; do not invent it from
   one run. The refactor itself should be mathematically identical.

### Stage B - Import the minimum engine seam into VLA

1. Copy only the required RobotTrack/RKNN/preprocess sources into
   `robottrack_runtime/vendor/minicpm_robot_track/`, retaining license notices and
   recording the source commit.
2. Build the imported code as a VLA-owned, ROS-independent library target.
3. Add the public engine boundary in the VLA package and hide RKNN/Policy details
   behind PImpl.
4. Keep the original model-zoo CLI unchanged as the pre-refactor Golden producer;
   do not add a compatibility wrapper there.

### Stage C - Persistent resources and memory-frame entry

1. Move the five models, tokenizer and Policy assets into `Impl` construction.
2. Add exact 384x384 RGB preprocessing/view validation without file I/O.
3. Move one-frame DINO/SigLIP, Adapter, Backbone and Head execution behind
   `infer()` while reusing the existing helpers.
4. Add output shape/finite validation before success.

### Stage D - Streaming state

1. Add the bounded coarse-feature history with the exact padding semantics above.
2. Add versioned instruction token cache.
3. Update history only after a fully successful inference.
4. Expose initialization/inference/cache/history counters for tests and status.

### Stage E - Compatibility and stability

1. Add a VLA-local offline harness using the persistent engine.
2. Compare its output with the unchanged model-zoo example against the frozen
   Golden gate.
3. Run repeated inference and failure recovery on the target board.
4. Only after parity is proven, connect the engine library to
   `robottrack_runtime`; do not copy RKNN implementation into the ROS package.

## 8. Verification Matrix

| ID | Requirement | Evidence required |
|---|---|---|
| RT-001 | Five models, tokenizer and assets initialize once per engine | Instrumented counters/log assertions over repeated inference |
| RT-002 | Exact RGB memory contract rejects bad pointer/size/shape/stride | Host-testable validation unit tests |
| RT-003 | History padding/order/eviction matches existing 31-frame semantics | Pure state tests for 0, 1, 30, 31 and 32 frames |
| RT-004 | Instruction cache is version coherent | Unit tests for hit, higher version, same-version text mismatch and rollback |
| RT-005 | Output is exactly 8x3 and finite | Unit/fault-injection tests plus board output checks |
| RT-006 | Offline wrapper remains compatible | Same CLI paths/output shape plus pre/post refactor Golden comparison |
| RT-007 | Repeated calls do not reload models or grow state without bound | Target-board 100 warmup + at least 1000 measured inferences, RSS/NPU records |
| RT-008 | Failure does not advance history or return stale success | Injected RKNN/output failure and recovery test |
| RT-009 | One owner invokes RKNN contexts | Runtime queue/worker integration test; no concurrent engine calls |

Numeric Golden and memory-growth thresholds remain intentionally open until the
pre-refactor board baseline is captured. Passing shape checks alone is not parity.

## 9. Planned File Scope

Read-only reference worktree (no planned edits):

- `examples/MiniCPM_RobotTrack/cpp/robot_track.h`
- `examples/MiniCPM_RobotTrack/cpp/robot_track.cc`
- `examples/MiniCPM_RobotTrack/cpp/robot_track_preprocess.h/.cc`
- `examples/MiniCPM_RobotTrack/cpp/main.cc`
- `examples/MiniCPM_RobotTrack/cpp/CMakeLists.txt`
- These files are used for provenance review and Golden generation only.

VLA-owned implementation:

- `rkros_ws/src/robottrack_runtime/vendor/minicpm_robot_track/**`
- `rkros_ws/src/robottrack_runtime/include/**`
- `rkros_ws/src/robottrack_runtime/src/**`
- `rkros_ws/src/robottrack_runtime/test/**`
- `rkros_ws/src/robottrack_bringup/**`

Do not couple the engine library to ROS, Harness, filesystem task state or
`robottrack_interfaces`.

## 10. Open Gates

1. Target board/model assets and an executable reference-demo Golden baseline.
2. Measured Golden variance from repeated runs to set an automatic pass threshold.
3. A completed license/provenance inventory for every imported source file.
4. ~~ROS2 Humble/colcon environment for the later adapter~~ — available and verified.

## 11. Host Implementation Status (2026-08-17)

Implemented in the VLA workspace:

- `InferenceEngine` plus `CreateEngine()` replacement seam.
- Exact RGB adapter, instruction/version core, output/time validation and monotonic sequence.
- Single worker with latest-frame replacement and observable replacement count.
- Deterministic Mock backend and explicit `rknn_unavailable` fail-closed backend.
- ROS image/instruction input, trajectory output, diagnostics and Mock-to-final-command launch test.
- Runtime core strict-warning and ASan/UBSan verification.

Still board-gated and `NOT RUN`:

- Import of licensed minimal model-zoo implementation into `vendor/`.
- Real five-model/Tokenizer/31-feature-history RKNN Engine.
- Offline Golden parity, target-board endurance, latency/RSS/NPU measurements and robot acceptance.

The completed host framework means those board tasks replace only the Engine implementation
and factory branch; they do not require a ROS/controller/supervisor redesign.
