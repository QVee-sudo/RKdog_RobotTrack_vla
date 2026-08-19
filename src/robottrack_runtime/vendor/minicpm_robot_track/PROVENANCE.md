# MiniCPM-RobotTrack vendor provenance

This directory contains the minimum persistent in-memory inference implementation
adapted for the VLA Runtime.

- Source repository: `rknn3-model-zoo`
- Source branch: `feature/minicpm-robottrack`
- Source commit: `340d112681b9b577b47389e803d906574e962304`
- Source files:
  - `examples/MiniCPM_RobotTrack/cpp/robot_track.cc`
  - `examples/MiniCPM_RobotTrack/cpp/robot_track_preprocess.cc`
  - `examples/MiniCPM_RobotTrack/cpp/robot_track_preprocess.h`
- Imported on: `2026-08-17`
- License: Apache License 2.0; see `LICENSE` in this directory.

The shared source checkout is read-only for this project. Demo-only JSONL, image
decode, NumPy debug/output and CLI code were intentionally not imported. Runtime
ownership, 31-frame streaming state and versioned instruction caching are maintained
in this VLA workspace.
