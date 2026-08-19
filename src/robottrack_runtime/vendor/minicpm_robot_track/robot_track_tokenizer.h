// Copyright (c) 2026 by Rockchip Electronics Co., Ltd. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#ifndef MINICPM_ROBOT_TRACK__ROBOT_TRACK_TOKENIZER_H_
#define MINICPM_ROBOT_TRACK__ROBOT_TRACK_TOKENIZER_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace minicpm_robot_track
{

class RobotTrackTokenizer
{
public:
  explicit RobotTrackTokenizer(const std::string & tokenizer_json_path);
  ~RobotTrackTokenizer();

  RobotTrackTokenizer(const RobotTrackTokenizer &) = delete;
  RobotTrackTokenizer & operator=(const RobotTrackTokenizer &) = delete;

  std::vector<std::int64_t> Encode(const std::string & text, std::size_t max_tokens) const;

private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace minicpm_robot_track

#endif  // MINICPM_ROBOT_TRACK__ROBOT_TRACK_TOKENIZER_H_
