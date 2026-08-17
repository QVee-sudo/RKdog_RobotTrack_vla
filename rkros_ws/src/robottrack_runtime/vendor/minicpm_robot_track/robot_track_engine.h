// Copyright (c) 2026 by Rockchip Electronics Co., Ltd. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.

#ifndef MINICPM_ROBOT_TRACK__ROBOT_TRACK_ENGINE_H_
#define MINICPM_ROBOT_TRACK__ROBOT_TRACK_ENGINE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace minicpm_robot_track
{

struct EngineConfig
{
  std::string model_dir;
  std::string policy_dir;
  std::uint32_t dino_core_mask{0xffU};
  std::uint32_t siglip_core_mask{0xffU};
  std::uint32_t policy_core_mask{0xffU};
};

struct RgbFrameView
{
  const std::uint8_t * data{nullptr};
  std::size_t size{0};
  std::size_t width{0};
  std::size_t height{0};
  std::size_t stride{0};
};

struct EngineStats
{
  std::uint64_t initialization_count{0};
  std::uint64_t inference_count{0};
  std::uint64_t inference_failures{0};
  std::uint64_t instruction_tokenizations{0};
  std::uint64_t instruction_cache_hits{0};
  std::size_t history_size{0};
};

class RobotTrackEngine
{
public:
  explicit RobotTrackEngine(const EngineConfig & config);
  ~RobotTrackEngine();

  RobotTrackEngine(const RobotTrackEngine &) = delete;
  RobotTrackEngine & operator=(const RobotTrackEngine &) = delete;

  bool SetInstruction(
    std::uint64_t version, const std::string & text, std::string * error);
  bool Infer(
    const RgbFrameView & frame, std::array<float, 24> * trajectory, std::string * error);
  void ResetHistory();
  EngineStats Stats() const;

private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace minicpm_robot_track

#endif  // MINICPM_ROBOT_TRACK__ROBOT_TRACK_ENGINE_H_
